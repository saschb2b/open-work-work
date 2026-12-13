#ifdef BZ_TESTS
/*
 * t_default_dnc.c — 1.29.2 lights a map whose script never calls SetDayNightModels with Lordaeron's day/night
 * models, whatever its tileset (#1041). tools/parity/probes/default-dnc-tint.j on DotA's Felwood terrain: a white cine
 * filter is (87, 149, 223) at midnight without the call, as under Lordaeron's light, where Felwood's makes it
 * (72, 186, 173). We published no model, so such a map (DotA) stayed unlit at every hour: its trees bright green at
 * night. A script that calls SetDayNightModels still gets the models it names.
 */
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

#define DDNC_BASE 60 // model index the capture hands out first; any index the test world does not use
#define DDNC_MAX 64 // models one frame may register here; the frame registers few besides the two DNC models

static PATHSTR ddnc_names[DDNC_MAX];
static uint32_t ddnc_count;
static int ddnc_cs[2]; /* the last index published to CS_TERRAIN_LIGHT_MODEL and CS_ENTITY_LIGHT_MODEL, -1 none */

static int ddnc_model(cstring_t name) {
    if (ddnc_count < DDNC_MAX) snprintf(ddnc_names[ddnc_count], sizeof(ddnc_names[0]), "%s", name ? name : "");
    return DDNC_BASE + (int)ddnc_count++;
}

static void ddnc_configstring(uint32_t index, cstring_t value) {
    if (index == CS_TERRAIN_LIGHT_MODEL || index == CS_ENTITY_LIGHT_MODEL)
        ddnc_cs[index - CS_TERRAIN_LIGHT_MODEL] = value ? atoi(value) : -1;
}

static void ddnc_write(pfWriteType_t type, void const *data) { (void)type; (void)data; }
static void ddnc_unicast(edict_t *ent) { (void)ent; }

/* The model path a light configstring names after the frame that starts the map's scripts. */
static cstring_t ddnc_light(uint32_t which) {
    int const k = ddnc_cs[which] - DDNC_BASE;
    return k >= 0 && k < DDNC_MAX && (uint32_t)k < ddnc_count ? ddnc_names[k] : "";
}

/* Loads the script, then runs main() as the map does: from the first frame's G_StartScripts. */
static void ddnc_start(cstring_t script) {
    int (*model)(cstring_t) = game_test_media.ModelIndex;
    void (*cs)(uint32_t, cstring_t) = gi.configstring;
    void (*write)(pfWriteType_t, void const *) = gi.Write;
    void (*unicast)(edict_t *) = gi.unicast;

    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(script));
    ddnc_count = 0;
    ddnc_cs[0] = ddnc_cs[1] = -1;
    game_test_media.ModelIndex = ddnc_model;
    gi.configstring = ddnc_configstring;
    gi.Write = ddnc_write;
    gi.unicast = ddnc_unicast;
    level.started = true;
    level.scriptsStarted = false;
    globals.RunFrame();
    T_ASSERT(level.scriptsStarted);
    game_test_media.ModelIndex = model;
    gi.configstring = cs;
    gi.Write = write;
    gi.unicast = unicast;
}

TEST(wc3_default_dnc, a_script_without_day_night_models_gets_lordaerons) {
    ddnc_start("function main takes nothing returns nothing\n"
               "endfunction\n");
    T_STREQ(ddnc_light(0), "Environment\\DNC\\DNCLordaeron\\DNCLordaeronTerrain\\DNCLordaeronTerrain.mdl");
    T_STREQ(ddnc_light(1), "Environment\\DNC\\DNCLordaeron\\DNCLordaeronUnit\\DNCLordaeronUnit.mdl");
    level.started = level.scriptsStarted = false;
    reset_entities();
}

TEST(wc3_default_dnc, a_scripts_own_day_night_models_replace_lordaerons) {
    ddnc_start("function main takes nothing returns nothing\n"
               "  call SetDayNightModels(\"Environment\\\\DNC\\\\DNCFelwood\\\\DNCFelwoodTerrain\\\\DNCFelwoodTerrain.mdl\","
               " \"Environment\\\\DNC\\\\DNCFelwood\\\\DNCFelwoodUnit\\\\DNCFelwoodUnit.mdl\")\n"
               "endfunction\n");
    T_STREQ(ddnc_light(0), "Environment\\DNC\\DNCFelwood\\DNCFelwoodTerrain\\DNCFelwoodTerrain.mdl");
    T_STREQ(ddnc_light(1), "Environment\\DNC\\DNCFelwood\\DNCFelwoodUnit\\DNCFelwoodUnit.mdl");
    level.started = level.scriptsStarted = false;
    reset_entities();
}

#endif
