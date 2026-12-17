#ifndef WC3_STARTUP_CVARS_H
#define WC3_STARTUP_CVARS_H

#include "common/common.h"

/* The console needs these defaults before reading configs and +set commands, before the game library loads. */
static inline void Game_InitCvars(void) {
    Cvar_GetD("fs_expansion", "0", 0, "0=RoC data/skin, 1=TFT data/skin (expose expansion archives)");
    Cvar_GetD("fs_expansion_archive_prefix", "", 0, "optional archive basename prefix hidden while fs_expansion is 0");
    Cvar_GetD("map", "", 0, "map file to load at startup (e.g. Maps/HumanCampaign1.w3m)");
    Cvar_GetD("ui_game_setup_map", "", 0, "map pre-selected in game setup UI");
    Cvar_GetD("wc3_load_units_from_map_data", "0", 0,
              "load preplaced units/items from war3mapUnits.doo instead of generated map-script creation");
    Cvar_GetD("wc3_cheat_starting_resources", "0", 0,
              "cheat: add 5000 gold and 5000 lumber to each human player's map-authored starting resources");
    Cvar_GetD("sv_hostname", "OpenWarcraft3", CVAR_ARCHIVE, "server name shown in lobby browser");
    Cvar_GetD("com_maxfps", "64", CVAR_ARCHIVE | CVAR_UI, "maximum client frame rate; 0=unlimited");
}

#endif
