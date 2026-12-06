#ifndef W3_JASSGEN_H
#define W3_JASSGEN_H

#include "games/warcraft-3/common/w3_mapfiles.h"
#include "common/stb_slk.h"

/* The parts of war3map.j World Editor 1.29.2 writes from war3map.w3i on every save
 * (docs/editor/scenario.md#the-map-script): config, InitCustomPlayerSlots, InitCustomTeams, InitAllyPriorities, the
 * Upgrades and TechTree sections, and main's environment lines and its InitUpgrades and InitTechTree calls.
 * W3_JassRewrite puts them into a script in World Editor's text form and leaves every other byte as it was; a part the
 * script holds in another form (written by hand or optimised) is left alone and reported. Shared by the editor's
 * Scenario and Map Properties dialogs (ed_scen.c, ed_props.c) and maptool -script, which measures it against the 1.29.2
 * maps' own scripts. M6's whole-script generation grows from here. */

typedef enum {
    JG_CONFIG,    /* function config */
    JG_SLOTS,     /* function InitCustomPlayerSlots */
    JG_TEAMS,     /* function InitCustomTeams */
    JG_ALLYPRI,   /* function InitAllyPriorities */
    JG_UPGRADES,  /* the Upgrades section: InitUpgrades_PlayerN and InitUpgrades */
    JG_TECHTREE,  /* the TechTree section: InitTechTree_PlayerN and InitTechTree */
    JG_MAIN,      /* main's lines from war3map.w3i: camera bounds, lights, fog, water, weather, sounds, music, and
                   * the InitUpgrades and InitTechTree calls */
    JG_COUNT
} w3JassPart_t;

/* What main's environment lines take from UI\WorldEditData.txt by the map's tileset letter ([TerrainLights] and
 * [UnitLights] by its light environment when it has one, [DayAmbience], [NightAmbience], [SoundEnvironment]). The
 * strings belong to the cache W3_JassEnv read them from. */
typedef struct {
    cstring_t terrainLight, unitLight, day, night, sound;
} w3JassEnv_t;

/* What a rewrite reads: the map's properties and terrain (camera bounds, weather area), its environment, and whether
 * an id of the tech list is an ability (AbilityData.slk or the map's war3map.w3a): World Editor writes an ability
 * unavailable with SetPlayerAbilityAvailable, a unit with SetPlayerTechMaxAllowed. */
typedef struct {
    w3iFile_t const *w3i;
    w3eFile_t const *w3e;
    w3JassEnv_t env;
    bool (*ability)(uint32_t id);
} w3JassIn_t;

/* A growing text: what a part generates or a rewrite produces. */
typedef struct {
    char *text;
    uint32_t len, cap;
} w3Text_t;

/* What W3_JassRewrite did, a bit per part: rewritten (its text changed), kept (already World Editor's text), or left
 * alone because the script holds it in another form. */
typedef struct {
    uint32_t changed, foreign;
} w3JassResult_t;

extern cstring_t const w3_jass_parts[JG_COUNT]; /* the parts' names for logs and maptool -script */

/* main's environment strings for a map from UI\WorldEditData.txt; a tileset the data lacks leaves its strings NULL,
 * logged (World Editor's note: "it will use the hard-coded default (Lordaeron)"). */
void W3_JassEnv(stbIniCache_t const *wedata, w3iFile_t const *w3i, w3JassEnv_t *env);
/* One part in World Editor's text form, lines ended by eol. */
void W3_JassPart(w3JassIn_t const *in, w3JassPart_t part, cstring_t eol, w3Text_t *out);
/* The part as the script holds it, its text in [*start, *end); false when the script has none. */
bool W3_JassFind(char const *script, uint32_t size, w3JassPart_t part, uint32_t *start, uint32_t *end);
/* A new script with every part World Editor writes from war3map.w3i in its text form (out->text, freed by the
 * caller); parts in another form are left as they are and logged. */
w3JassResult_t W3_JassRewrite(w3JassIn_t const *in, char const *script, uint32_t size, w3Text_t *out);
void W3_TextFree(w3Text_t *t);

#endif
