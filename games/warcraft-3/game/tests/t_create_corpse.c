#ifdef BZ_TESTS
/* #3074: CreateCorpse was a stub that returned null, UnitSuspendDecay did nothing and the decay events never came.
 * Measured in 1.29.2 with tools/parity/probes/create-corpse.j, suspend-decay.j and corpse-raise.j
 * (docs/games/warcraft-3/script-corpses.md). */
#include "t_utils.h"
#include "units/corpse_decay.h"

#define CCP_SECONDS(s) ((uint32_t)((s) * 1000.0f / FRAMETIME + 0.5f)) // frames that cover s seconds of game time

/* UnitData.slk's deathType: the Footman's 3 (raise and decay), the Gryphon's 2 (bones alone), the Peasant's 1 and the
 * Paladin's 2. A type without the decay bit leaves no corpse. A Footman falls for 3 s. */
static char const ccp_units[] =
    "ID;PWXL;N;EBB;Y6;X3\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"deathType\"\nC;Y1;X3;K\"death\"\n"
    "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K3\nC;Y2;X3;K3\n"
    "C;Y3;X1;K\"hgry\"\nC;Y3;X2;K2\nC;Y3;X3;K3\n"
    "C;Y4;X1;K\"hpea\"\nC;Y4;X2;K1\nC;Y4;X3;K3\n"
    "C;Y5;X1;K\"Hpal\"\nC;Y5;X2;K2\nC;Y5;X3;K3\n"
    "C;Y6;X1;K\"hhou\"\nC;Y6;X2;K2\nC;Y6;X3;K3\nE\n";

static char const ccp_script[] =
    "globals\n"
    "  string ccp_log = \"\"\n"
    "  unit ccp_u = null\n"
    "  integer ccp_decays = 0\n"
    "  integer ccp_own = 0\n"
    "endglobals\n"
    "function ccp_alive takes unit u returns string\n"
    "  if GetUnitState(u, UNIT_STATE_LIFE) > 0.0 then\n"
    "    return \" alive|\"\n"
    "  endif\n"
    "  return \" dead|\"\n"
    "endfunction\n"
    "function ccp_filter takes nothing returns boolean\n"
    "  set ccp_log = ccp_log + \"filter\" + ccp_alive(GetFilterUnit())\n"
    "  return true\n"
    "endfunction\n"
    "function ccp_enter takes nothing returns nothing\n"
    "  set ccp_log = ccp_log + \"enter\" + ccp_alive(GetEnteringUnit())\n"
    "endfunction\n"
    "function ccp_decay takes nothing returns nothing\n"
    "  set ccp_decays = ccp_decays + 1\n"
    "  if GetDecayingUnit() == GetTriggerUnit() then\n"
    "    set ccp_log = ccp_log + \"decay\" + ccp_alive(GetDecayingUnit())\n"
    "  endif\n"
    "endfunction\n"
    "function ccp_revivable takes nothing returns nothing\n"
    "  call BJassAssert(false, \"a Hero's corpse of CreateCorpse turned revivable\")\n"
    "endfunction\n"
    "function ccp_make takes integer id returns nothing\n"
    "  set ccp_u = CreateCorpse(Player(0), id, 320.0, 64.0, 45.0)\n"
    "endfunction\n"
    "function ccp_foot takes nothing returns nothing\n"
    "  local integer food = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED)\n"
    "  set ccp_log = \"\"\n"
    "  call ccp_make('hfoo')\n"
    "  set ccp_log = ccp_log + \"back|\"\n"
    "  call BJassAssert(GetUnitTypeId(ccp_u) == 'hfoo', \"type\")\n"
    "  call BJassAssert(GetOwningPlayer(ccp_u) == Player(0), \"owner\")\n"
    "  call BJassAssert(GetUnitX(ccp_u) == 320.0 and GetUnitY(ccp_u) == 64.0, \"place\")\n"
    "  call BJassAssert(RAbsBJ(GetUnitFacing(ccp_u) - 45.0) < 0.1, \"facing\")\n"
    "  call BJassAssert(IsUnitType(ccp_u, UNIT_TYPE_DEAD), \"dead\")\n"
    "  call BJassAssert(GetUnitCurrentOrder(ccp_u) == 0, \"order\")\n"
    "  call BJassAssert(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED) == food, \"food\")\n"
    "endfunction\n"
    "function ccp_foot_log takes nothing returns nothing\n"
    "  call BJassAssert(ccp_log == \"filter alive|decay dead|back|enter dead|\", ccp_log)\n"
    "endfunction\n"
    "function ccp_none takes nothing returns nothing\n"
    "  call BJassAssert(CreateCorpse(Player(0), 'hpea', 0.0, 0.0, 0.0) == null, \"no decay bit\")\n"
    "  call BJassAssert(CreateCorpse(Player(0), 'zzzz', 0.0, 0.0, 0.0) == null, \"unknown type\")\n"
    "  call BJassAssert(CreateCorpse(null, 'hfoo', 0.0, 0.0, 0.0) == null, \"no player\")\n"
    "endfunction\n"
    "function ccp_gryphon takes nothing returns nothing\n"
    "  call ccp_make('hgry')\n"
    "  call BJassAssert(ccp_decays == 0, \"bones alone tell of no decay\")\n"
    "endfunction\n"
    "function ccp_hero takes nothing returns nothing\n"
    "  call ccp_make('Hpal')\n"
    "endfunction\n"
    "function ccp_farm takes nothing returns nothing\n"
    "  call ccp_make('hhou')\n"
    "endfunction\n"
    "function ccp_revive takes nothing returns nothing\n"
    "  call BJassAssert(ReviveHero(ccp_u, 0.0, 0.0, false), \"ReviveHero\")\n"
    "  call BJassAssert(GetUnitState(ccp_u, UNIT_STATE_LIFE) > 0.0, \"lives\")\n"
    "endfunction\n"
    "function ccp_suspend takes nothing returns nothing\n"
    "  call UnitSuspendDecay(ccp_u, true)\n"
    "endfunction\n"
    "function ccp_resume takes nothing returns nothing\n"
    "  call UnitSuspendDecay(ccp_u, false)\n"
    "endfunction\n"
    "function ccp_own_decay takes nothing returns nothing\n"
    "  set ccp_own = ccp_own + 1\n"
    "  call BJassAssert(ccp_decays == 1, \"its player's trigger runs first\")\n"
    "endfunction\n"
    "function ccp_kill takes nothing returns nothing\n"
    "  local trigger own = CreateTrigger()\n"
    "  set ccp_u = CreateUnit(Player(0), 'hfoo', 320.0, 64.0, 0.0)\n"
    "  call TriggerRegisterUnitEvent(own, ccp_u, ConvertUnitEvent(54))\n"
    "  call TriggerAddAction(own, function ccp_own_decay)\n"
    "  call KillUnit(ccp_u)\n"
    "  call BJassAssert(ccp_decays == 0, \"a dying unit does not decay yet\")\n"
    "endfunction\n"
    "function ccp_decayed_once takes nothing returns nothing\n"
    "  call BJassAssert(ccp_decays == 1 and ccp_own == 1, \"decays \" + I2S(ccp_decays) + \", its own \" + I2S(ccp_own))\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local region r = CreateRegion()\n"
    "  local trigger t = CreateTrigger()\n"
    "  call RegionAddRect(r, Rect(-900.0, -900.0, 900.0, 900.0))\n"
    "  call TriggerRegisterEnterRegion(t, r, Filter(function ccp_filter))\n"
    "  call TriggerAddAction(t, function ccp_enter)\n"
    "  set t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), ConvertPlayerUnitEvent(21), null)\n"
    "  call TriggerAddAction(t, function ccp_decay)\n"
    "  set t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), ConvertPlayerUnitEvent(43), null)\n"
    "  call TriggerAddAction(t, function ccp_revivable)\n"
    "endfunction\n";

/* What a test changes outside the per-test reset: UnitData and the four decay times, as the probes set them. */
static struct {
    slkTestData_t *rows, *old;
    float flesh, bone, structure, dissipate;
} ccp;

static void ccp_begin(void) {
    ccp.flesh = game.constants.decayTime, ccp.bone = game.constants.boneDecayTime;
    ccp.structure = game.constants.structureDecayTime, ccp.dissipate = game.constants.dissipateTime;
    reset_entities();
    setup_test_world();
    ccp.rows = parse_slk_string(ccp_units);
    ccp.old = G_SetSLKRows("UnitData", ccp.rows);
    game.constants.decayTime = 4.0f, game.constants.boneDecayTime = 10.0f;
    game.constants.structureDecayTime = 7.0f, game.constants.dissipateTime = 6.0f;
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass(ccp_script));
}

static void ccp_end(void) {
    reset_entities();
    setup_test_world();
    G_SetSLKRows("UnitData", ccp.old);
    free_slk_rows(ccp.rows);
    game.constants.decayTime = ccp.flesh, game.constants.boneDecayTime = ccp.bone;
    game.constants.structureDecayTime = ccp.structure, game.constants.dissipateTime = ccp.dissipate;
}

static void ccp_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "t_create_corpse: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* The one dead unit of the scene. */
static edict_t *ccp_corpse(void) {
    FILTER_EDICTS(ent, ent->inuse && (ent->svflags & SVF_DEADMONSTER)) return ent;
    return NULL;
}

static edict_t *ccp_make(cstring_t function) {
    ccp_call(function);
    edict_t *corpse = ccp_corpse();
    T_NOT_NULL(corpse);
    return corpse;
}

static void ccp_run(float seconds) {
    FOR_LOOP(i, CCP_SECONDS(seconds)) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
}

/* The corpse is there just before `seconds` are over and gone just after. */
static void ccp_lasts(edict_t *corpse, float seconds) {
    uint32_t const serial = corpse->serial;
    ccp_run(seconds - 0.5f);
    T_ASSERT(corpse->inuse && corpse->serial == serial);
    ccp_run(1.0f);
    T_ASSERT(!corpse->inuse || corpse->serial != serial);
}

TEST(wc3_create_corpse, lays_a_dead_unit_that_enters_and_decays_at_once) {
    ccp_begin();
    edict_t *corpse = ccp_make("ccp_foot");
    T_ASSERT(corpse->s.renderfx & RF_NO_SHADOW);
    T_ASSERT(corpse->s.flags & EF_NOT_SELECTABLE);
    T_ASSERT(G_UnitIsRaisableCorpse(corpse));
    globals.RunFrame();
    ccp_call("ccp_foot_log");
    ccp_end();
}

TEST(wc3_create_corpse, gives_null_for_a_type_that_leaves_no_corpse) {
    ccp_begin();
    ccp_call("ccp_none");
    T_NULL(ccp_corpse());
    ccp_end();
}

TEST(wc3_create_corpse, lasts_for_flesh_and_bones) {
    ccp_begin();
    ccp_lasts(ccp_make("ccp_foot"), 14.0f);
    ccp_end();
}

/* 1.29.2 puts a corpse and a living unit at the world's edge when they are wanted beyond it: on the lower bound, one
 * cell inside the upper one. */
TEST(wc3_create_corpse, beyond_the_map_lies_at_its_edge) {
    ccp_begin();
    box2_t const world = CM_GetWorldBounds();
    vec2_t const below = { world.min.x - 1000.0f, 0.0f }, above = { world.max.x + 500.0f, world.max.y + 700.0f };
    edict_t const *left = G_CreateCorpse(0, MAKEFOURCC('h','f','o','o'), &below, 0.0f);
    edict_t const *corner = G_CreateCorpse(0, MAKEFOURCC('h','f','o','o'), &above, 0.0f);
    edict_t const *living = unit_create(0, MAKEFOURCC('h','f','o','o'), &below, 0.0f);
    T_FEQ(left->s.origin2.x, world.min.x, 0.01f);
    T_FEQ(corner->s.origin2.x, world.max.x - 32.0f, 0.01f);
    T_FEQ(corner->s.origin2.y, world.max.y - 32.0f, 0.01f);
    T_FEQ(living->s.origin2.x, world.min.x, 0.01f);
    ccp_end();
}

/* Without the raise bit there is no flesh, and no decay event. */
TEST(wc3_create_corpse, of_a_type_without_flesh_is_bones_at_once) {
    ccp_begin();
    ccp_lasts(ccp_make("ccp_gryphon"), 10.0f);
    ccp_end();
}

TEST(wc3_create_corpse, of_a_building_takes_the_structure_time) {
    ccp_begin();
    ccp_lasts(ccp_make("ccp_farm"), 7.0f);
    ccp_end();
}

/* 1.29.2 removes it after the bones' time: it neither dissipates nor waits for an Altar. */
TEST(wc3_create_corpse, of_a_hero_decays_like_bones) {
    ccp_begin();
    ccp_lasts(ccp_make("ccp_hero"), 10.0f);
    ccp_end();
}

TEST(wc3_create_corpse, of_a_hero_can_be_revived) {
    ccp_begin();
    edict_t *hero = ccp_make("ccp_hero");
    ccp_call("ccp_revive");
    ccp_run(12.0f);
    T_ASSERT(hero->inuse && !M_IsDead(hero));
    ccp_end();
}

/* 1.29.2 draws it standing, its Stand clip in a loop (input-corpses.j). A killed Hero's model without a Decay clip hides
 * (t_dead_unit_lifecycle.c), and ours hid this one too. */
TEST(wc3_create_corpse, of_a_hero_is_seen_standing) {
    static testSeq_t const clips[] = { { "Stand", 100, 500 }, { "Death", 600, 800 }, { "Dissipate", 900, 1200 } };
    ccp_begin();
    edict_t *hero = ccp_make("ccp_hero");
    hero->s.model = test_register_model("ccp_hero", clips, 3);
    ccp_call("ccp_resume");
    uint32_t wraps = 0, last = hero->s.frame;
    FOR_LOOP(i, 20) {
        level.time += FRAMETIME;
        globals.RunFrame();
        T_ASSERT(hero->s.frame >= 100 && hero->s.frame < 500);
        wraps += hero->s.frame < last;
        last = hero->s.frame;
    }
    T_ASSERT(wraps >= 2);
    T_ASSERT(!(hero->s.renderfx & RF_HIDDEN));
    ccp_end();
}

/* 1.29.2 shows no button for it; a Hero who died keeps his (input-corpses.j). */
TEST(wc3_create_corpse, of_a_hero_has_a_button_only_when_revived) {
    ccp_begin();
    gameClient_t *client = &game.clients[0];
    client->ps.number = 0;
    edict_t *hero = ccp_make("ccp_hero");
    T_ASSERT(!G_UnitShowsHeroShortcut(client, hero));
    ccp_call("ccp_revive");
    T_ASSERT(G_UnitShowsHeroShortcut(client, hero));
    unit_die(hero, NULL);
    T_ASSERT(G_UnitShowsHeroShortcut(client, hero));
    ccp_end();
}

/* The four ways of 1.29.2: suspended, a corpse stays; resumed in either phase, or only told to go on, it starts its
 * bones' time anew. */
TEST(wc3_suspend_decay, holds_the_corpse_and_resumes_at_fresh_bones) {
    ccp_begin();
    edict_t *corpse = ccp_make("ccp_foot");
    ccp_call("ccp_suspend");
    ccp_run(30.0f);
    T_ASSERT(corpse->inuse && (corpse->svflags & SVF_DEADMONSTER));
    ccp_call("ccp_resume");
    ccp_lasts(corpse, 10.0f);
    ccp_end();
}

TEST(wc3_suspend_decay, resumed_bones_start_anew) {
    ccp_begin();
    edict_t *corpse = ccp_make("ccp_foot");
    ccp_run(8.0f);
    ccp_call("ccp_suspend");
    ccp_run(12.0f);
    ccp_call("ccp_resume");
    ccp_lasts(corpse, 10.0f);
    ccp_end();
}

TEST(wc3_suspend_decay, resume_alone_starts_the_bones) {
    ccp_begin();
    edict_t *corpse = ccp_make("ccp_foot");
    ccp_run(1.0f);
    ccp_call("ccp_resume");
    ccp_lasts(corpse, 10.0f);
    ccp_end();
}

/* Blizzard.j waits for the death to end before it suspends; a call before that does nothing. */
TEST(wc3_suspend_decay, does_nothing_to_a_unit_that_still_falls) {
    ccp_begin();
    edict_t *corpse = ccp_make("ccp_kill");
    ccp_call("ccp_suspend");
    ccp_run(30.0f);
    T_ASSERT(!corpse->inuse || !(corpse->svflags & SVF_DEADMONSTER));
    ccp_end();
}

/* A suspended corpse is still a corpse: raised, it dies and decays like any other. */
TEST(wc3_suspend_decay, ends_with_the_corpse) {
    ccp_begin();
    edict_t *corpse = ccp_make("ccp_foot");
    ccp_call("ccp_suspend");
    T_ASSERT(G_UnitIsRaisableCorpse(corpse));
    G_ReviveCorpse(corpse, 1.0f);
    unit_die(corpse, NULL);
    uint32_t const serial = corpse->serial;
    ccp_run(30.0f);
    T_ASSERT(!corpse->inuse || corpse->serial != serial);
    ccp_end();
}

TEST(wc3_suspend_decay, survives_a_save) {
    PATHSTR file;
    strlcpy(file, Test_TempPath("suspend-decay.bin"), sizeof(file));
    ccp_begin();
    edict_t *corpse = ccp_make("ccp_foot");
    ccp_call("ccp_suspend");
    T_ASSERT(WriteGame(file));
    ccp_call("ccp_resume");
    T_ASSERT(ReadGame(file));
    remove(file);
    ccp_run(30.0f);
    T_ASSERT(corpse->inuse && (corpse->svflags & SVF_DEADMONSTER));
    ccp_call("ccp_resume");
    ccp_lasts(corpse, 10.0f);
    ccp_end();
}

/* 1.29.2 raised EVENT_PLAYER_UNIT_DECAY 3 s after a Footman's death, when its death time was over, and the corpse's own
 * EVENT_UNIT_DECAY after it (native-events.j); ours raised the two the other way round. */
TEST(wc3_decay_event, comes_when_the_death_is_over) {
    ccp_begin();
    ccp_make("ccp_kill");
    ccp_run(8.0f);
    ccp_call("ccp_decayed_once");
    ccp_end();
}
#endif
