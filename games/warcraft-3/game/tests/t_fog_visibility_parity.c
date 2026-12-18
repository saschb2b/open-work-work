#ifdef BZ_TESTS
/*
 * t_fog_visibility_parity.c - Warcraft III 1.29.2 fog-of-war visibility parity (#2794):
 *   - FogEnable(false) with FogMaskEnable(true) reveals explored ground and units on it, while keeping
 *     never-explored ground and enemy/neutral units there masked (fog-vis-combos.j, fog-blackmask-probe.j).
 *   - IsUnitFogged and IsUnitMasked report unit fog/mask state for non-visible units (fog-blackmask-probe.j).
 *   - CreateFogModifierRect/Radius/RadiusLoc honor afterUnits: false applies before unit sight so own/allied
 *     units still illuminate the area; true applies after unit sight (fog-modifiers-sweep.j).
 *   - MAP_FOG_HIDE_TERRAIN disables the war3map.w3i 0x0010 dark mask and strategic markers (cfg-hide-terrain.j).
 *   - G_RunMapConfig invokes config() via jass_hasfunction (not literal "function config") and always runs
 *     G_GameOptionsAfterConfig(), preserving visibility flags across multi-player/LAN-guest ClientBegin.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../g_minimap_markers.h"
#include "common/game_options.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
bool run_test_jass(cstring_t src);
bool run_test_jass_reforged(cstring_t src);

static edict_t *fvp_unit(uint32_t id, uint32_t player, float x, float y, bool building) {
    edict_t *u = alloc_test_unit(id, x, y);
    u->s.player = player;
    u->svflags |= SVF_MONSTER;
    u->s.model = 1;
    u->health.value = u->health.max_value = 100.0f;
    u->runtime.sight_radius.day = u->runtime.sight_radius.night = 400.0f;
    if (building) u->runtime.flags |= UNIT_BALANCE_BUILDING;
    return u;
}

static void fvp_reset_flags(void) {
    FOR_LOOP(i, game.max_clients)
        game.clients[i].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK | RDF_DARKMASK | RDF_NOMINIMAPFOG);
    ((mapInfo_t *)level.mapinfo)->flags &= ~masked_area_are_partially_visible;
    level.setup.map_flags = 0;
}

/* Retail 1.29.2 (fog-vis-combos.j, fog-blackmask-probe.j): FogEnable(false) alone reveals explored cells
 * and units standing on them, while never-explored ground and units on it stay masked/hidden. */
TEST(wc3_fog_visibility_parity, fog_off_without_mask_off_keeps_unexplored_units_hidden) {
    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);
    fvp_reset_flags();

    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "endfunction\n"));
    edict_t *own = fvp_unit(MAKEFOURCC('h','f','o','o'), 0, -900.0f, -900.0f, false);
    edict_t *ef_left = fvp_unit(MAKEFOURCC('h','f','o','o'), 1, -256.0f, 128.0f, false);
    edict_t *ef_right = fvp_unit(MAKEFOURCC('h','f','o','o'), 1, 256.0f, 128.0f, false);
    edict_t *eb_right = fvp_unit(MAKEFOURCC('h','b','a','r'), 1, 256.0f, -128.0f, true);
    edict_t *ogre_right = fvp_unit(MAKEFOURCC('n','o','g','r'), PLAYER_NEUTRAL_AGGRESSIVE, 448.0f, 128.0f, false);
    (void)own;

    /* Explore left side only, then let it fall back to fogged. */
    G_FowSetStateRect(&(fogWrite_t){ 0, WC3_FOG_STATE_FOGGED, false },
                      &(box2_t){ { -512.0f, -384.0f }, { -64.0f, 384.0f } });
    G_FowUpdate();

    /* Step 1: FogEnable(true), FogMaskEnable(true) -> neither enemy visible. */
    T_ASSERT(!G_FowPointIsVisible(0, &ef_left->s.origin2));
    T_ASSERT(!G_FowPointIsVisible(0, &ef_right->s.origin2));
    T_ASSERT(!G_FowPlayerCanHoverEntity(0, ef_left));
    T_ASSERT(!G_FowPlayerCanHoverEntity(0, ef_right));
    T_ASSERT(!G_FowPlayerCanSeeEntity(0, ef_right));

    /* Step 2: FogEnable(false), FogMaskEnable(true) -> explored left visible, unexplored right still hidden. */
    game.clients[0].ps.rdflags |= RDF_NOFOG;
    T_ASSERT(G_FowPointIsVisible(0, &ef_left->s.origin2));
    T_ASSERT(!G_FowPointIsVisible(0, &ef_right->s.origin2));
    T_ASSERT(G_FowPlayerCanHoverEntity(0, ef_left));
    T_ASSERT(G_FowPlayerCanSeeEntity(0, ef_left));
    T_ASSERT(!G_FowPlayerCanHoverEntity(0, ef_right));
    T_ASSERT(!G_FowPlayerCanSeeEntity(0, ef_right));
    T_ASSERT(!G_FowPlayerCanHoverEntity(0, eb_right));
    T_ASSERT(!G_FowPlayerCanSeeEntity(0, eb_right));
    T_ASSERT(!G_FowPlayerCanHoverEntity(0, ogre_right));
    T_ASSERT(!G_FowPlayerCanSeeEntity(0, ogre_right));

    /* Step 3: FogEnable(false), FogMaskEnable(false) -> both explored and unexplored visible. */
    game.clients[0].ps.rdflags |= RDF_NOFOGMASK;
    T_ASSERT(G_FowPointIsVisible(0, &ef_right->s.origin2));
    T_ASSERT(G_FowPlayerCanHoverEntity(0, ef_right));
    T_ASSERT(G_FowPlayerCanSeeEntity(0, ef_right));
    T_ASSERT(G_FowPlayerCanSeeEntity(0, eb_right));
    T_ASSERT(G_FowPlayerCanSeeEntity(0, ogre_right));

    fvp_reset_flags();
    G_FowShutdown();
}

/* Retail 1.29.2 (fog-blackmask-probe.j): IsUnitVisible, IsUnitFogged, and IsUnitMasked agree with
 * terrain visibility across all four (FogEnable, FogMaskEnable) combinations. */
TEST(wc3_fog_visibility_parity, unit_fogged_and_masked_natives_match_retail) {
    static cstring_t const script =
        "globals\n"
        "  player p0 = null\n"
        "  unit ownU = null\n"
        "  unit efL = null\n"
        "  unit efR = null\n"
        "endglobals\n"
        "function B2S takes boolean b returns string\n"
        "  if b then\n    return \"1\"\n  endif\n  return \"0\"\n"
        "endfunction\n"
        "function U takes unit u returns string\n"
        "  return B2S(IsUnitVisible(u, p0)) + B2S(IsUnitFogged(u, p0)) + B2S(IsUnitMasked(u, p0))\n"
        "endfunction\n"
        "function Check takes string tag, string o, string l, string r returns nothing\n"
        "  local string got = U(ownU) + \" \" + U(efL) + \" \" + U(efR)\n"
        "  local string want = o + \" \" + l + \" \" + r\n"
        "  call BJassAssert(got == want, tag + \": got \" + got + \" want \" + want)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set p0 = Player(0)\n"
        "  set ownU = CreateUnit(p0, 'hfoo', -900.0, -900.0, 270.0)\n"
        "  set efL = CreateUnit(Player(1), 'hfoo', -256.0, 128.0, 270.0)\n"
        "  set efR = CreateUnit(Player(1), 'hfoo', 256.0, 128.0, 270.0)\n"
        "  call SetFogStateRect(p0, FOG_OF_WAR_FOGGED, Rect(-512.0, -384.0, -64.0, 384.0), false)\n"
        "endfunction\n"
        "function step0 takes nothing returns nothing\n"
        "  call Check(\"both-on\", \"100\", \"010\", \"001\")\n"
        "  call FogEnable(false)\n"
        "endfunction\n"
        "function step1 takes nothing returns nothing\n"
        "  call Check(\"fog-off\", \"100\", \"100\", \"001\")\n"
        "  call FogEnable(true)\n"
        "  call FogMaskEnable(false)\n"
        "endfunction\n"
        "function step2 takes nothing returns nothing\n"
        "  call Check(\"mask-off\", \"100\", \"010\", \"010\")\n"
        "  call FogEnable(false)\n"
        "endfunction\n"
        "function step3 takes nothing returns nothing\n"
        "  call Check(\"both-off\", \"100\", \"100\", \"100\")\n"
        "  call FogEnable(true)\n"
        "  call FogMaskEnable(true)\n"
        "endfunction\n";
    static cstring_t const steps[] = { "step0", "step1", "step2", "step3", NULL };

    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);
    fvp_reset_flags();
    T_ASSERT(run_test_jass(script));
    /* Give the fixture Footman sight so ownU sees its own ground. */
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].class_id == MAKEFOURCC('h','f','o','o'))
            g_edicts[i].runtime.sight_radius.day = g_edicts[i].runtime.sight_radius.night = 400.0f;
    level.started = level.scriptsStarted = true;
    globals.RunFrame();
    for (cstring_t const *s = steps; *s && !jass_rterror_pending(level.vm); s++) {
        jass_callbyname(level.vm, *s, false);
        globals.RunFrame();
    }
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "JASS: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    fvp_reset_flags();
    G_FowShutdown();
}

/* Retail 1.29.2 (fog-modifiers-sweep.j): afterUnits=false runs before unit sight so own units still
 * reveal FOGGED/MASKED modifiers; afterUnits=true runs after unit sight and suppresses unit sight. */
TEST(wc3_fog_visibility_parity, fog_modifier_after_units_controls_order_against_unit_sight) {
    static cstring_t const script =
        "globals\n"
        "  fogmodifier fm = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "endfunction\n"
        "function fog_before takes nothing returns nothing\n"
        "  set fm = CreateFogModifierRect(Player(0), FOG_OF_WAR_FOGGED, Rect(-512.0, -512.0, 512.0, 512.0), false, false)\n"
        "  call FogModifierStart(fm)\n"
        "endfunction\n"
        "function fog_after takes nothing returns nothing\n"
        "  call DestroyFogModifier(fm)\n"
        "  set fm = CreateFogModifierRect(Player(0), FOG_OF_WAR_FOGGED, Rect(-512.0, -512.0, 512.0, 512.0), false, true)\n"
        "  call FogModifierStart(fm)\n"
        "endfunction\n"
        "function mask_before takes nothing returns nothing\n"
        "  call DestroyFogModifier(fm)\n"
        "  set fm = CreateFogModifierRadius(Player(0), FOG_OF_WAR_MASKED, 0.0, 0.0, 512.0, false, false)\n"
        "  call FogModifierStart(fm)\n"
        "endfunction\n"
        "function mask_after takes nothing returns nothing\n"
        "  call DestroyFogModifier(fm)\n"
        "  set fm = CreateFogModifierRadiusLoc(Player(0), FOG_OF_WAR_MASKED, Location(0.0, 0.0), 512.0, false, true)\n"
        "  call FogModifierStart(fm)\n"
        "endfunction\n";

    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);
    fvp_reset_flags();
    T_ASSERT(run_test_jass_reforged(script));
    fvp_unit(MAKEFOURCC('h','f','o','o'), 0, 0.0f, 0.0f, false);

    jass_callbyname(level.vm, "fog_before", false);
    G_FowUpdate();
    T_EQ(G_FowPointState(0, &(vec2_t){ 0.0f, 0.0f }), WC3_FOG_STATE_VISIBLE);

    jass_callbyname(level.vm, "fog_after", false);
    G_FowUpdate();
    T_EQ(G_FowPointState(0, &(vec2_t){ 0.0f, 0.0f }), WC3_FOG_STATE_FOGGED);

    jass_callbyname(level.vm, "mask_before", false);
    G_FowUpdate();
    T_EQ(G_FowPointState(0, &(vec2_t){ 0.0f, 0.0f }), WC3_FOG_STATE_VISIBLE);

    jass_callbyname(level.vm, "mask_after", false);
    G_FowUpdate();
    T_EQ(G_FowPointState(0, &(vec2_t){ 0.0f, 0.0f }), WC3_FOG_STATE_MASKED);

    T_ASSERT(!jass_rterror_pending(level.vm));
    fvp_reset_flags();
    G_FowShutdown();
}

/* Retail 1.29.2 (cfg-hide-terrain.j): MAP_FOG_HIDE_TERRAIN disables the w3i 0x0010 dark mask and hides
 * strategic minimap markers on unexplored terrain. */
TEST(wc3_fog_visibility_parity, map_fog_hide_terrain_disables_dark_mask) {
    reset_entities();
    setup_test_world();
    G_FowInit();
    fvp_reset_flags();

    ((mapInfo_t *)level.mapinfo)->flags |= masked_area_are_partially_visible;
    T_ASSERT(G_FowDarkMask());
    G_FowAuthorMask();
    T_ASSERT(game.clients[0].ps.rdflags & RDF_DARKMASK);

    level.setup.map_flags |= WC3_MAP_FOG_HIDE_TERRAIN;
    T_ASSERT(!G_FowDarkMask());
    G_FowAuthorMask();
    T_ASSERT(!(game.clients[0].ps.rdflags & RDF_DARKMASK));

    fvp_reset_flags();
    G_FowShutdown();
}

/* G_RunMapConfig runs config() even with non-space whitespace ("function\tconfig") and applies
 * MAP_FOG_ALWAYS_VISIBLE + preserves RDF_NOFOG/RDF_NOFOGMASK across host and LAN-guest ClientBegin. */
TEST(wc3_fog_visibility_parity, config_whitespace_and_lan_guest_client_begin_preserve_visibility) {
    static char const script[] =
        "function\tconfig takes nothing returns nothing\n"
        "  call SetMapFlag(MAP_FOG_ALWAYS_VISIBLE, true)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "endfunction\n";
    mapInfo_t *info;

    reset_entities();
    setup_test_world();
    level.scriptsConfigured = false;
    level.scriptsStarted = false;
    memset(&level.setup, 0, sizeof(level.setup));
    G_FowInit();
    fvp_reset_flags();

    info = (mapInfo_t *)level.mapinfo;
    info->lobbyOptions = WC3_GAME_OPTIONS_DEFAULT;
    FOR_LOOP(p, 2) {
        info->players[p] = (mapPlayer_t){ .used = true, .playerType = kPlayerTypeHuman, .lobbyResolved = true };
        game.clients[p].mapplayer = &info->players[p];
        game.clients[p].ps.number = p;
        g_edicts[p].client = &game.clients[p];
    }

    G_GameOptionsInitMap(info);
    T_ASSERT(run_test_jass(script));
    info->mapscript = (string_t)script;
    G_RunMapConfig();
    info->mapscript = NULL;

    T_ASSERT(level.scriptsConfigured);
    T_ASSERT(level.setup.map_flags & WC3_MAP_FOG_ALWAYS_VISIBLE);
    /* Host (slot 0) and LAN guest (slot 1) both receive and preserve full visibility across ClientBegin. */
    FOR_LOOP(p, 2) {
        T_EQ(game.clients[p].ps.rdflags & (RDF_NOFOG | RDF_NOFOGMASK), RDF_NOFOG | RDF_NOFOGMASK);
        globals.ClientBegin(&g_edicts[p]);
        T_EQ(game.clients[p].ps.rdflags & (RDF_NOFOG | RDF_NOFOGMASK), RDF_NOFOG | RDF_NOFOGMASK);
        T_ASSERT(G_FowPointIsVisible(p, &(vec2_t){ 500.0f, 500.0f }));
    }

    FOR_LOOP(p, 2) game.clients[p].mapplayer = NULL;
    fvp_reset_flags();
    G_FowShutdown();
}

/* ForForce(GetPlayersAll(), ...) creating CreateFogModifierRectBJ(true, GetEnumPlayer(), FOG_OF_WAR_VISIBLE,
 * GetPlayableMapRect() / GetWorldBounds()) reveals the map for both host and LAN guest (including non-slot-0). */
TEST(wc3_fog_visibility_parity, for_force_fog_modifier_rect_and_set_fog_state_reveal_all_seated_players) {
    static cstring_t const script =
        "function RevealOne takes nothing returns nothing\n"
        "  local fogmodifier fm = CreateFogModifierRect(GetEnumPlayer(), FOG_OF_WAR_VISIBLE, GetWorldBounds(), true, false)\n"
        "  call FogModifierStart(fm)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local force all = CreateForce()\n"
        "  call ForceEnumPlayers(all, null)\n"
        "  call ForForce(all, function RevealOne)\n"
        "  call DestroyForce(all)\n"
        "endfunction\n";
    mapInfo_t *info;

    reset_entities();
    setup_test_world();
    G_FowInit();
    fvp_reset_flags();

    info = (mapInfo_t *)level.mapinfo;
    /* Slot 0 holds map player 1 (non-slot-0 human); slot 1 holds map player 2 (LAN guest). */
    info->players[1] = (mapPlayer_t){ .used = true, .playerType = kPlayerTypeHuman, .lobbyResolved = true };
    info->players[2] = (mapPlayer_t){ .used = true, .playerType = kPlayerTypeHuman, .lobbyResolved = true };
    game.clients[0].ps.number = 1; game.clients[0].mapplayer = &info->players[1]; g_edicts[0].client = &game.clients[0];
    game.clients[1].ps.number = 2; game.clients[1].mapplayer = &info->players[2]; g_edicts[1].client = &game.clients[1];
    FOR_LOOP(i, 2) G_FowConnectPlayer(game.clients[i].ps.number);

    T_ASSERT(run_test_jass_reforged(script));
    G_FowUpdate();
    FOR_LOOP(i, 2) {
        uint32_t const p = game.clients[i].ps.number;
        T_EQ(G_FowPointState(p, &(vec2_t){ 500.0f, 500.0f }), WC3_FOG_STATE_VISIBLE);
        T_ASSERT(G_FowPointIsVisible(p, &(vec2_t){ -500.0f, -500.0f }));
    }

    /* Direct SetFogStateRect FOGGED + FogEnable(false) makes that explored rect visible while leaving
     * unexplored ground masked for both host and guest. */
    G_FowShutdown();
    G_FowInit();
    FOR_LOOP(i, 2) G_FowConnectPlayer(game.clients[i].ps.number);
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  call SetFogStateRect(Player(1), FOG_OF_WAR_FOGGED, Rect(-512.0, -512.0, 0.0, 0.0), false)\n"
        "  call SetFogStateRect(Player(2), FOG_OF_WAR_FOGGED, Rect(-512.0, -512.0, 0.0, 0.0), false)\n"
        "  call FogEnable(false)\n"
        "endfunction\n"));
    G_FowUpdate();
    FOR_LOOP(i, 2) {
        uint32_t const p = game.clients[i].ps.number;
        T_EQ(G_FowPointState(p, &(vec2_t){ -256.0f, -256.0f }), WC3_FOG_STATE_VISIBLE);
        T_EQ(G_FowPointState(p, &(vec2_t){ 512.0f, 512.0f }), WC3_FOG_STATE_MASKED);
        T_ASSERT(G_FowPointIsVisible(p, &(vec2_t){ -256.0f, -256.0f }));
        T_ASSERT(!G_FowPointIsVisible(p, &(vec2_t){ 512.0f, 512.0f }));
    }

    /* Restore default slot numbering for subsequent tests. */
    FOR_LOOP(i, 2) {
        game.clients[i].ps.number = i;
        game.clients[i].mapplayer = NULL;
    }
    info->players[1] = info->players[2] = (mapPlayer_t){ 0 };
    fvp_reset_flags();
    G_FowShutdown();
}
#endif
