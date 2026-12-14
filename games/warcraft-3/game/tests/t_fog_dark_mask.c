#ifdef BZ_TESTS
/*
 * war3map.w3i flag 0x0010, World Editor's "Masked areas are partially visible". A 1.29.2 probe on (2)BootyBay with the
 * flag set and on a copy with it cleared (issue #513, docs/games/warcraft-3/minimap-playable-area.md) settled what it
 * does: with it, never-explored ground draws dimmed instead of black, its doodads and neutral buildings show there, and
 * the minimap shows the map's gold mines, neutral buildings and creep camps; without it the ground is black and the
 * minimap shows none of them. Units and other players' buildings stay hidden either way, and IsFogMaskEnabled() stays
 * true: the flag is not FogMaskEnable.
 */
#include "test.h"
#include "../g_local.h"
#include "../g_minimap_markers.h"
#include "games/warcraft-3/common/minimap.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
bool run_test_jass(cstring_t src);

#define FDM_GOLD_MODEL 103 // model index the test registers for MinimapResource

static char const fdm_skin[] = "[Default]\nMinimapResource=UI\\Minimap\\MiniMap-Goldmine.mdl\n";

static int fdm_model_index(cstring_t path) {
    return strstr(path, "Goldmine") ? FDM_GOLD_MODEL : 1;
}

typedef struct {
    stbIniCache_t theme, saved_theme;
    int (*old_model_index)(cstring_t);
} fdmFixture_t;

static void fdm_set_flag(bool dark) {
    mapInfo_t *info = (mapInfo_t *)level.mapinfo;
    SET_FLAG(info->flags, masked_area_are_partially_visible, dark);
}

static void fdm_begin(fdmFixture_t *f, bool dark) {
    memset(f, 0, sizeof(*f));
    reset_entities();
    setup_test_world();
    fdm_set_flag(dark);
    f->saved_theme = game.config.theme;
    T_ASSERT(Stb_IniCacheLoadBuffer(&f->theme, fdm_skin));
    game.config.theme = f->theme;
    f->old_model_index = game_test_media.ModelIndex;
    game_test_media.ModelIndex = fdm_model_index;
    G_MinimapMarkersReset();
    G_FowInit();
    G_FowConnectPlayer(0);
    G_FowConnectPlayer(1);
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
}

static void fdm_end(fdmFixture_t *f) {
    G_FowShutdown();
    reset_entities();
    G_MinimapMarkersReset();
    game_test_media.ModelIndex = f->old_model_index;
    game.config.theme = f->saved_theme;
    Stb_IniCacheFree(&f->theme);
    SET_FLAG(game.clients[0].ps.rdflags, RDF_NOFOGMASK | RDF_DARKMASK, false);
    fdm_set_flag(false);
    level.started = false;
    level.scriptsStarted = false;
}

static void fdm_frame(void) {
    level.started = true;
    level.scriptsStarted = true;
    globals.RunFrame();
}

static edict_t *fdm_unit(uint32_t type, uint32_t player, float x, float y) {
    edict_t *unit = alloc_test_unit(type, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->s.model = 1;
    unit->health.value = unit->health.max_value = 100.0f;
    return unit;
}

static edict_t *fdm_building(uint32_t type, uint32_t player, float x, float y) {
    edict_t *building = fdm_unit(type, player, x, y);
    building->runtime.flags |= UNIT_BALANCE_BUILDING;
    return building;
}

static edict_t *fdm_mine(float x, float y) {
    static UnitAbilities_t const agld = { .abilList = "Agld" };
    edict_t *mine = fdm_building(MAKEFOURCC('n','g','o','l'), PLAYER_NEUTRAL_PASSIVE, x, y);
    mine->data.UnitAbilities = &agld;
    mine->s.flags |= EF_RESOURCE_SOURCE;
    mine->resources = 12500;
    return mine;
}

/* A tree: map scenery, which the snapshot sends once its cell is explored. */
static edict_t *fdm_tree(float x, float y) {
    edict_t *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), x, y);
    tree->s.model = 1;
    tree->s.player = PLAYER_NEUTRAL_PASSIVE; /* not the edict's default player 0, whose own sight would show it */
    tree->svflags |= SVF_STATIC_SCENERY;
    return tree;
}

static uint32_t fdm_count(uint32_t player, wc3MinimapContact_t contact) {
    uint32_t count = 0;
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        entityState_t state;
        if (!ent->inuse || !ent->s.model || i < game.max_clients || !globals.CanSeeEntity(player, ent)) continue;
        state = ent->s;
        globals.CustomizeEntity(player, ent, &state);
        if (wc3_minimap_contact_get(state.effect_flags) == contact) count++;
    }
    return count;
}

TEST(wc3_fog_dark_mask, the_map_flag_asks_every_view_for_the_dark_mask) {
    fdmFixture_t f;

    fdm_begin(&f, true);
    fdm_frame();
    T_ASSERT(game.clients[0].ps.rdflags & RDF_DARKMASK);
    /* Not FogMaskEnable(false): retail's IsFogMaskEnabled() is true on such a map. */
    T_ASSERT(!(game.clients[0].ps.rdflags & RDF_NOFOGMASK));
    fdm_end(&f);

    fdm_begin(&f, false);
    fdm_frame();
    T_ASSERT(!(game.clients[0].ps.rdflags & RDF_DARKMASK));
    fdm_end(&f);
}

TEST(wc3_fog_dark_mask, a_saved_view_flag_follows_the_map_not_the_save) {
    fdmFixture_t f;

    fdm_begin(&f, false);
    game.clients[0].ps.rdflags |= RDF_DARKMASK; /* as restored from a save of another map */
    fdm_frame();
    T_ASSERT(!(game.clients[0].ps.rdflags & RDF_DARKMASK));
    fdm_end(&f);
}

/* Retail draws no mine, neutral building or camp icon over black-masked ground. */
TEST(wc3_fog_dark_mask, map_markers_need_the_dark_mask) {
    fdmFixture_t f;

    fdm_begin(&f, false);
    fdm_mine(700.0f, 700.0f);
    fdm_frame();
    T_EQ(fdm_count(0, WC3_MINIMAP_CONTACT_GOLD_MINE), 0);
    fdm_end(&f);

    fdm_begin(&f, true);
    fdm_mine(700.0f, 700.0f);
    fdm_frame();
    T_EQ(fdm_count(0, WC3_MINIMAP_CONTACT_GOLD_MINE), 1);
    fdm_end(&f);
}

/* 1.29.2 draws a creep camp's pulsing disc over the mine or neutral building beside it: on (2)BootyBay those icons
 * dimmed and turned orange with the pulse, the mines without a camp stayed yellow (#1353). We drew the camps under. */
TEST(wc3_fog_dark_mask, camps_draw_over_mines_and_neutral_buildings) {
    T_ASSERT(wc3_minimap_contact_layer(WC3_MINIMAP_CONTACT_CREEP_CAMP) > wc3_minimap_contact_layer(WC3_MINIMAP_CONTACT_GOLD_MINE));
    T_ASSERT(wc3_minimap_contact_layer(WC3_MINIMAP_CONTACT_CREEP_CAMP) > wc3_minimap_contact_layer(WC3_MINIMAP_CONTACT_NEUTRAL_BUILDING));
    T_ASSERT(wc3_minimap_contact_layer(WC3_MINIMAP_CONTACT_CREEP_CAMP) > wc3_minimap_contact_layer(WC3_MINIMAP_CONTACT_UNIT));
    T_EQ(wc3_minimap_contact_layer(WC3_MINIMAP_CONTACT_GOLD_MINE), wc3_minimap_contact_layer(WC3_MINIMAP_CONTACT_HERO));
}

/* Under the dark mask retail shows the ground's doodads and the neutral buildings, dimmed; an enemy barracks, a
 * footman and a creep there stay hidden. FogMaskEnable(false) shows the same as fogged ground. */
TEST(wc3_fog_dark_mask, scenery_and_neutral_buildings_show_on_never_explored_ground) {
    fdmFixture_t f;
    edict_t *tree, *lab, *barracks, *footman, *ogre;

    FOR_LOOP(pass, 3) {
        bool const dark = pass == 1, nomask = pass == 2;
        fdm_begin(&f, dark);
        if (nomask) game.clients[0].ps.rdflags |= RDF_NOFOGMASK;
        tree = fdm_tree(600.0f, 600.0f);
        lab = fdm_building(MAKEFOURCC('n','g','a','d'), PLAYER_NEUTRAL_PASSIVE, -600.0f, 600.0f);
        barracks = fdm_building(MAKEFOURCC('h','b','a','r'), 1, 600.0f, -600.0f);
        footman = fdm_unit(MAKEFOURCC('h','f','o','o'), 1, -600.0f, -600.0f);
        ogre = fdm_unit(MAKEFOURCC('n','o','g','r'), PLAYER_NEUTRAL_AGGRESSIVE, 0.0f, 600.0f);
        fdm_frame();
        T_EQ(globals.CanSeeEntity(0, tree), dark || nomask);
        T_EQ(globals.CanSeeEntity(0, lab), dark || nomask);
        T_ASSERT(!globals.CanSeeEntity(0, barracks));
        T_ASSERT(!globals.CanSeeEntity(0, footman));
        T_ASSERT(!globals.CanSeeEntity(0, ogre));
        /* Drawn, not known: gameplay visibility (targeting, selection, triggers) still says unexplored. */
        T_ASSERT(!G_FowPlayerCanSeeEntity(0, lab));
        T_ASSERT(!G_UnitCanBeSelected(&game.clients[0], lab));
        /* Nor is it a minimap contact of its own: on a dark-mask map its marker is (map_markers_need_the_dark_mask). */
        {
            entityState_t state = lab->s;
            globals.CustomizeEntity(0, lab, &state);
            T_EQ(wc3_minimap_contact_get(state.effect_flags), WC3_MINIMAP_CONTACT_NONE);
        }
        fdm_end(&f);
    }
}
#endif
