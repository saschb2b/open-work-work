/*
 * w3_jassgen.c - the parts of war3map.j World Editor 1.29.2 writes from war3map.w3i (w3_jassgen.h,
 * docs/editor/scenario.md#the-map-script). Each part is a function of the map's players, forces, ally priorities,
 * upgrades, techs, camera bounds and environment, written in World Editor's text: four-space indents, "Player(N)",
 * reals with one decimal, fog values with three. The forms were read off the 187 1.29.2 maps' scripts; maptool -script
 * measures them against every one.
 */
#include "games/warcraft-3/common/w3_jassgen.h"
#include "games/warcraft-3/common/w3_props.h"
#include "common/mapinfo.h"
#include <stdarg.h>

#define W3_JASS_LINE 1024     // bytes; the longest generated line (main's SetCameraBounds) is under 400
#define W3_JASS_GROW 4096     // bytes a text grows by at least, so a part does not reallocate per line
#define W3_WEATHER_SPAN 128.0f // world units per terrain tile: the weather area spans the terrain's vertices

/* Where a part sits in a script and which lines World Editor writes in it; a part holding another line is not its
 * form and is left alone. The Upgrades and TechTree parts are sections: a header comment and their functions. */
typedef struct {
    cstring_t name;       /* the function, or the section's header word */
    bool section;         /* a section: its header comment and functions, inserted before the Players section */
    bool optional;        /* absent when it has nothing to say; then its text ends with a blank line */
    cstring_t lines[16];  /* the statements it may hold, by their start after the indent; NULL ends */
} w3JassForm_t;

static w3JassForm_t const w3_jass_forms[JG_COUNT] = {
    [JG_CONFIG] = { "config", false, false, {
        "call SetMapName(", "call SetMapDescription(", "call SetPlayers(", "call SetTeams(", "call SetGamePlacement(",
        "call DefineStartLocation(", "// Player setup", "call InitCustomPlayerSlots(", "call SetPlayerSlotAvailable(",
        "call InitGenericPlayerSlots(", "call InitCustomTeams(", "call InitAllyPriorities(" } },
    [JG_SLOTS] = { "InitCustomPlayerSlots", false, false, {
        "// Player ", "call SetPlayerStartLocation(", "call ForcePlayerStartLocation(", "call SetPlayerColor(",
        "call SetPlayerRacePreference(", "call SetPlayerRaceSelectable(", "call SetPlayerController(" } },
    [JG_TEAMS] = { "InitCustomTeams", false, false, {
        "// Force: ", "call SetPlayerTeam(", "call SetPlayerState(", "//   ", "call SetPlayerAllianceState",
        "call SetPlayerAlliance(" } },
    [JG_ALLYPRI] = { "InitAllyPriorities", false, true, { "call SetStartLocPrioCount(", "call SetStartLocPrio(" } },
    [JG_UPGRADES] = { "Upgrades", true, true, {
        "//", "function InitUpgrades", "endfunction", "call SetPlayerTechResearched(", "call SetPlayerTechMaxAllowed(",
        "call InitUpgrades_Player" } },
    [JG_TECHTREE] = { "TechTree", true, true, {
        "//", "function InitTechTree", "endfunction", "call SetPlayerTechMaxAllowed(",
        "call SetPlayerAbilityAvailable(", "call InitTechTree_Player" } },
    [JG_MAIN] = { "main", false, false, { NULL } },
};

/* main's lines World Editor writes from war3map.w3i at its top, in its order; the lines after them (sounds, regions,
 * cameras, units, triggers) come from other files and stay. */
static cstring_t const w3_main_env[] = {
    "local weathereffect we", "call SetCameraBounds(", "call SetDayNightModels(", "call SetTerrainFogEx(",
    "call SetWaterBaseColor(", "set we = AddWeatherEffect( Rect(", "call EnableWeatherEffect( we, true )",
    "call NewSoundEnvironment(", "call SetAmbientDaySound(", "call SetAmbientNightSound(", "call SetMapMusic(",
};

/* main's calls the upgrade and tech parts are made before: the first of these after the environment lines. */
static cstring_t const w3_main_after[] = {
    "call CreateAllDestructables(", "call CreateAllItems(", "call InitRandomGroups(", "call CreateAllUnits(",
    "call InitBlizzard(",
};

/* war3map.w3i's player types and races as World Editor names them in the script (common.j's MAP_CONTROL_ and
 * RACE_PREF_): a type or race past the table is written as the first, logged. */
static cstring_t const w3_controls[] = { "USER", "USER", "COMPUTER", "NEUTRAL", "RESCUABLE" };
static cstring_t const w3_races[] = { "RANDOM", "HUMAN", "ORC", "UNDEAD", "NIGHTELF" };

/* The force flags whose players World Editor joins pairwise, with the comment and the Blizzard.j call it writes.
 * TODO: no 1.29.2 map shares units or advanced unit control; their comments are not read off a map. */
static struct {
    uint32_t flag;
    cstring_t comment, call;
} const w3_alliances[] = {
    { allied_force_1, "Allied", "SetPlayerAllianceStateAllyBJ" },
    { share_vision, "Shared Vision", "SetPlayerAllianceStateVisionBJ" },
    { share_unit_control, "Shared Units", "SetPlayerAllianceStateControlBJ" },
    { share_advanced_unit_control, "Advanced Unit Control", "SetPlayerAllianceStateFullControlBJ" },
};

static cstring_t const w3_rule = "//***************************************************************************";

cstring_t const w3_jass_parts[JG_COUNT] = {
    "config", "InitCustomPlayerSlots", "InitCustomTeams", "InitAllyPriorities", "Upgrades", "TechTree", "main",
};

void W3_TextFree(w3Text_t *t) { free(t->text), *t = (w3Text_t){ 0 }; }

static void W3_Append(w3Text_t *t, char const *text, uint32_t len) {
    if (t->len + len + 1 > t->cap)
        t->cap = MAX(t->cap * 2, t->len + len + 1 + W3_JASS_GROW), t->text = realloc(t->text, t->cap);
    memcpy(t->text + t->len, text, len), t->len += len, t->text[t->len] = '\0';
}

/* One line: four spaces per indent, the formatted text, the script's line end. */
static void W3_Line(w3Text_t *t, cstring_t eol, int indent, cstring_t fmt, ...) {
    char line[W3_JASS_LINE];
    va_list args;
    va_start(args, fmt);
    int const n = vsnprintf(line, sizeof(line), fmt, args);
    va_end(args);
    if (n >= (int)sizeof(line)) fprintf(stderr, "w3_jassgen: a line is longer than %d bytes, cut\n", W3_JASS_LINE);
    FOR_LOOP(i, indent) W3_Append(t, "    ", 4);
    W3_Append(t, line, (uint32_t)MIN(MAX(n, 0), (int)sizeof(line) - 1));
    W3_Append(t, eol, (uint32_t)strlen(eol));
}

/* A JASS string literal's body: World Editor doubles the backslashes of a path. */
static void W3_Quote(cstring_t in, char *out, size_t size) {
    size_t n = 0;
    for (; in && *in && n + 2 < size; in++) {
        if (*in == '\\' || *in == '"') out[n++] = '\\';
        out[n++] = *in;
    }
    out[n] = '\0';
}

static cstring_t W3_Pick(cstring_t const *names, uint32_t count, uint32_t value, cstring_t what) {
    if (value < count) return names[value];
    fprintf(stderr, "w3_jassgen: war3map.w3i %s %u has no script name, written as %s\n", what, value, names[0]);
    return names[0];
}

/* Start locations a player has a priority for, counted over the w3i players its masks name, itself too as World
 * Editor counts it; with p NULL, whether any player has one: without, World Editor writes no InitAllyPriorities. */
static uint32_t W3_AllyPriCount(w3iFile_t const *w, w3iPlayer_t const *p) {
    uint32_t count = 0;
    if (!p) {
        FOR_EACH_ARRAY(w3iPlayer_t, q, w->playerList) count += W3_AllyPriCount(w, q);
        return count;
    }
    FOR_EACH_ARRAY(w3iPlayer_t, o, w->playerList) count += ((p->allyHigh | p->allyLow) >> o->number) & 1;
    return count;
}

static void W3_Config(w3JassIn_t const *in, cstring_t eol, w3Text_t *t) {
    w3iFile_t const *w = in->w3i;
    uint32_t const players = ARRAY_COUNT(w->playerList);
    W3_Line(t, eol, 0, "function config takes nothing returns nothing");
    W3_Line(t, eol, 1, "call SetMapName( \"%s\" )", w->name ? w->name : "");
    W3_Line(t, eol, 1, "call SetMapDescription( \"%s\" )", w->desc ? w->desc : "");
    W3_Line(t, eol, 1, "call SetPlayers( %u )", players);
    W3_Line(t, eol, 1, "call SetTeams( %u )", players);
    W3_Line(t, eol, 1, "call SetGamePlacement( MAP_PLACEMENT_TEAMS_TOGETHER )");
    W3_Line(t, eol, 0, "");
    FOR_LOOP(i, players)
        W3_Line(t, eol, 1, "call DefineStartLocation( %u, %.1f, %.1f )", i, w->playerList[i].start[0],
                w->playerList[i].start[1]);
    W3_Line(t, eol, 0, "");
    W3_Line(t, eol, 1, "// Player setup");
    W3_Line(t, eol, 1, "call InitCustomPlayerSlots(  )");
    if (w->flags & use_custom_forces)
        W3_Line(t, eol, 1, "call InitCustomTeams(  )");
    else {
        FOR_EACH_ARRAY(w3iPlayer_t, p, w->playerList)
            if (p->type == kPlayerTypeHuman) W3_Line(t, eol, 1, "call SetPlayerSlotAvailable( Player(%u), MAP_CONTROL_USER )", p->number);
        W3_Line(t, eol, 1, "call InitGenericPlayerSlots(  )");
    }
    if (W3_AllyPriCount(w, NULL)) W3_Line(t, eol, 1, "call InitAllyPriorities(  )");
    W3_Line(t, eol, 0, "endfunction");
}

static void W3_Slots(w3JassIn_t const *in, cstring_t eol, w3Text_t *t) {
    w3iFile_t const *w = in->w3i;
    W3_Line(t, eol, 0, "function InitCustomPlayerSlots takes nothing returns nothing");
    FOR_LOOP(i, ARRAY_COUNT(w->playerList)) {
        w3iPlayer_t const *p = &w->playerList[i];
        uint32_t const n = p->number;
        W3_Line(t, eol, 0, "");
        W3_Line(t, eol, 1, "// Player %u", n);
        W3_Line(t, eol, 1, "call SetPlayerStartLocation( Player(%u), %u )", n, i);
        if (p->flags & fixed_start_position) W3_Line(t, eol, 1, "call ForcePlayerStartLocation( Player(%u), %u )", n, i);
        W3_Line(t, eol, 1, "call SetPlayerColor( Player(%u), ConvertPlayerColor(%u) )", n, n);
        W3_Line(t, eol, 1, "call SetPlayerRacePreference( Player(%u), RACE_PREF_%s )", n,
                W3_Pick(w3_races, sizeof(w3_races) / sizeof(*w3_races), p->race, "race"));
        W3_Line(t, eol, 1, "call SetPlayerRaceSelectable( Player(%u), %s )", n,
                !(w->flags & fixed_player_setting_for_custom_forces) || p->flags & race_selectable ? "true" : "false");
        W3_Line(t, eol, 1, "call SetPlayerController( Player(%u), MAP_CONTROL_%s )", n,
                W3_Pick(w3_controls, sizeof(w3_controls) / sizeof(*w3_controls), p->type, "player type"));
    }
    W3_Line(t, eol, 0, "");
    W3_Line(t, eol, 0, "endfunction");
}

/* Each pair of a force's players, both ways, in the players' order: one call per flag the force has; a force of one
 * player has no pairs and then no block. */
static void W3_Pairs(w3iFile_t const *w, w3iForce_t const *f, uint32_t members, cstring_t eol, w3Text_t *t) {
    FOR_LOOP(k, sizeof(w3_alliances) / sizeof(*w3_alliances)) {
        if (!(f->flags & w3_alliances[k].flag) || members < 2) continue;
        W3_Line(t, eol, 1, "//   %s", w3_alliances[k].comment);
        FOR_EACH_ARRAY(w3iPlayer_t, a, w->playerList) FOR_EACH_ARRAY(w3iPlayer_t, b, w->playerList)
            if (a != b && f->players & (1u << a->number) && f->players & (1u << b->number))
                W3_Line(t, eol, 1, "call %s( Player(%u), Player(%u), true )", w3_alliances[k].call, a->number, b->number);
        W3_Line(t, eol, 0, "");
    }
}

static void W3_Teams(w3JassIn_t const *in, cstring_t eol, w3Text_t *t) {
    w3iFile_t const *w = in->w3i;
    W3_Line(t, eol, 0, "function InitCustomTeams takes nothing returns nothing");
    FOR_LOOP(i, ARRAY_COUNT(w->forces)) {
        w3iForce_t const *f = &w->forces[i];
        uint32_t members = 0;
        FOR_EACH_ARRAY(w3iPlayer_t, p, w->playerList) members += (f->players >> p->number) & 1;
        if (!members) continue; /* a force of none of the map's players is not written */
        W3_Line(t, eol, 1, "// Force: %s", f->name ? f->name : "");
        FOR_EACH_ARRAY(w3iPlayer_t, p, w->playerList) {
            if (!(f->players & (1u << p->number))) continue;
            W3_Line(t, eol, 1, "call SetPlayerTeam( Player(%u), %u )", p->number, i);
            if (f->flags & allied_victory)
                W3_Line(t, eol, 1, "call SetPlayerState( Player(%u), PLAYER_STATE_ALLIED_VICTORY, 1 )", p->number);
        }
        W3_Line(t, eol, 0, "");
        W3_Pairs(w, f, members, eol, t);
    }
    W3_Line(t, eol, 0, "endfunction");
}

/* Each player's ally priorities: the other start locations in the players' order, low where the low mask names one
 * (a player in both masks is low), high otherwise; nothing when no player has any. */
static void W3_AllyPri(w3JassIn_t const *in, cstring_t eol, w3Text_t *t) {
    w3iFile_t const *w = in->w3i;
    if (!W3_AllyPriCount(w, NULL)) return;
    W3_Line(t, eol, 0, "function InitAllyPriorities takes nothing returns nothing");
    FOR_LOOP(i, ARRAY_COUNT(w->playerList)) {
        w3iPlayer_t const *p = &w->playerList[i];
        uint32_t const count = W3_AllyPriCount(w, p);
        uint32_t slot = 0;
        if (!count) continue;
        W3_Line(t, eol, 0, "");
        W3_Line(t, eol, 1, "call SetStartLocPrioCount( %u, %u )", i, count);
        FOR_LOOP(j, ARRAY_COUNT(w->playerList)) {
            uint32_t const bit = 1u << w->playerList[j].number;
            if (j == i || !((p->allyHigh | p->allyLow) & bit)) continue;
            W3_Line(t, eol, 1, "call SetStartLocPrio( %u, %u, %u, MAP_LOC_PRIO_%s )", i, slot++, j,
                    p->allyLow & bit ? "LOW" : "HIGH");
        }
    }
    W3_Line(t, eol, 0, "endfunction");
    W3_Line(t, eol, 0, "");
}

static void W3_Header(cstring_t word, cstring_t eol, w3Text_t *t) {
    W3_Line(t, eol, 0, "%s", w3_rule);
    W3_Line(t, eol, 0, "//*");
    W3_Line(t, eol, 0, "//*  %s", word);
    W3_Line(t, eol, 0, "//*");
    W3_Line(t, eol, 0, "%s", w3_rule);
    W3_Line(t, eol, 0, "");
}

/* Whether another entry researches the same upgrade for the player to a higher level: World Editor writes only the
 * highest (AzureTowerDefense's 'Redt' 1 and 2 are one line, 2). */
static bool W3_Outresearched(w3iFile_t const *w, w3iUpgrade_t const *u, uint32_t n) {
    FOR_EACH_ARRAY(w3iUpgrade_t, v, w->upgrades)
        if (v->id == u->id && v->avail == upgrade_researched && v->level > u->level && v->players & (1u << n)) return true;
    return false;
}

/* A player's lines of the Upgrades section: researched levels and unavailable ones, in war3map.w3i's order. */
static uint32_t W3_UpgradeLines(w3JassIn_t const *in, uint32_t n, cstring_t eol, w3Text_t *t) {
    uint32_t lines = 0;
    FOR_EACH_ARRAY(w3iUpgrade_t, u, in->w3i->upgrades) {
        if (!(u->players & (1u << n)) || u->avail == upgrade_available) continue;
        if (u->avail == upgrade_researched && W3_Outresearched(in->w3i, u, n)) continue;
        if (t && u->avail == upgrade_researched)
            W3_Line(t, eol, 1, "call SetPlayerTechResearched( Player(%u), '%.4s', %u )", n, (char const *)&u->id, u->level + 1);
        else if (t)
            W3_Line(t, eol, 1, "call SetPlayerTechMaxAllowed( Player(%u), '%.4s', %u )", n, (char const *)&u->id, u->level);
        lines++;
    }
    return lines;
}

static uint32_t W3_TechLines(w3JassIn_t const *in, uint32_t n, cstring_t eol, w3Text_t *t) {
    uint32_t lines = 0;
    FOR_EACH_ARRAY(w3iTech_t, u, in->w3i->techs) {
        if (!(u->players & (1u << n))) continue;
        if (t && in->ability(u->id))
            W3_Line(t, eol, 1, "call SetPlayerAbilityAvailable( Player(%u), '%.4s', false )", n, (char const *)&u->id);
        else if (t)
            W3_Line(t, eol, 1, "call SetPlayerTechMaxAllowed( Player(%u), '%.4s', 0 )", n, (char const *)&u->id);
        lines++;
    }
    return lines;
}

/* The Upgrades or TechTree section: a function per player with lines, then the one calling them; empty when no
 * player has any, and then the script has no section. */
static void W3_Section(w3JassIn_t const *in, bool tech, cstring_t eol, w3Text_t *t) {
    w3iFile_t const *w = in->w3i;
    uint32_t (*const lines)(w3JassIn_t const *, uint32_t, cstring_t, w3Text_t *) = tech ? W3_TechLines : W3_UpgradeLines;
    cstring_t const name = tech ? "InitTechTree" : "InitUpgrades";
    bool any = false;
    FOR_EACH_ARRAY(w3iPlayer_t, p, w->playerList) any |= lines(in, p->number, eol, NULL) > 0;
    if (!any) return;
    W3_Header(tech ? "TechTree" : "Upgrades", eol, t);
    FOR_EACH_ARRAY(w3iPlayer_t, p, w->playerList) {
        if (!lines(in, p->number, eol, NULL)) continue;
        W3_Line(t, eol, 0, "function %s_Player%u takes nothing returns nothing", name, p->number);
        lines(in, p->number, eol, t);
        W3_Line(t, eol, 0, "endfunction");
        W3_Line(t, eol, 0, "");
    }
    W3_Line(t, eol, 0, "function %s takes nothing returns nothing", name);
    FOR_EACH_ARRAY(w3iPlayer_t, p, w->playerList)
        if (lines(in, p->number, eol, NULL)) W3_Line(t, eol, 1, "call %s_Player%u(  )", name, p->number);
    W3_Line(t, eol, 0, "endfunction");
    W3_Line(t, eol, 0, "");
}

/* main's environment lines, in World Editor's order. */
static void W3_MainEnv(w3JassIn_t const *in, cstring_t eol, w3Text_t *t) {
    w3iFile_t const *w = in->w3i;
    w3eFile_t const *e = in->w3e;
    float c[8];
    char a[MAX_PATHLEN], b[MAX_PATHLEN];
    bool const tft = w->format >= 25;
    W3_PlayableEdges(w, e, c);
    if (tft && w->weather) W3_Line(t, eol, 1, "local weathereffect we");
    W3_Line(t, eol, 1, "call SetCameraBounds( %.1f + GetCameraMargin(CAMERA_MARGIN_LEFT), %.1f + GetCameraMargin(CAMERA_MARGIN_BOTTOM), "
            "%.1f - GetCameraMargin(CAMERA_MARGIN_RIGHT), %.1f - GetCameraMargin(CAMERA_MARGIN_TOP), "
            "%.1f + GetCameraMargin(CAMERA_MARGIN_LEFT), %.1f - GetCameraMargin(CAMERA_MARGIN_TOP), "
            "%.1f - GetCameraMargin(CAMERA_MARGIN_RIGHT), %.1f + GetCameraMargin(CAMERA_MARGIN_BOTTOM) )",
            c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7]);
    W3_Quote(in->env.terrainLight, a, sizeof(a)), W3_Quote(in->env.unitLight, b, sizeof(b));
    W3_Line(t, eol, 1, "call SetDayNightModels( \"%s\", \"%s\" )", a, b);
    if (tft && w->flags & W3I_TERRAIN_FOG)
        W3_Line(t, eol, 1, "call SetTerrainFogEx( %u, %.1f, %.1f, %.3f, %.3f, %.3f, %.3f )", w->fogStyle, w->fogStart,
                w->fogEnd, w->fogDense, w->fogColor[2] / 255.0f, w->fogColor[1] / 255.0f, w->fogColor[0] / 255.0f);
    if (tft && w->flags & W3I_WATER_TINT)
        W3_Line(t, eol, 1, "call SetWaterBaseColor( %u, %u, %u, %u )", w->water[2], w->water[1], w->water[0], w->water[3]);
    if (tft && w->weather && e) {
        float const x = e->center[0], y = e->center[1];
        W3_Line(t, eol, 1, "set we = AddWeatherEffect( Rect(%.1f,%.1f,%.1f,%.1f), '%.4s' )", x, y,
                x + (float)(e->width - 1) * W3_WEATHER_SPAN, y + (float)(e->height - 1) * W3_WEATHER_SPAN,
                (char const *)&w->weather);
        W3_Line(t, eol, 1, "call EnableWeatherEffect( we, true )");
    }
    cstring_t const sound = tft && w->soundEnv && *w->soundEnv ? w->soundEnv : in->env.sound;
    W3_Line(t, eol, 1, "call NewSoundEnvironment( \"%s\" )", sound ? sound : "");
    W3_Line(t, eol, 1, "call SetAmbientDaySound( \"%s\" )", in->env.day ? in->env.day : "");
    W3_Line(t, eol, 1, "call SetAmbientNightSound( \"%s\" )", in->env.night ? in->env.night : "");
    W3_Line(t, eol, 1, "call SetMapMusic( \"Music\", true, 0 )");
}

void W3_JassEnv(stbIniCache_t const *wedata, w3iFile_t const *w3i, w3JassEnv_t *env) {
    char const ground[2] = { (char)w3i->ground, 0 };
    char const light[2] = { (char)(w3i->format >= 25 && w3i->light ? w3i->light : w3i->ground), 0 };
    *env = (w3JassEnv_t){
        .terrainLight = Stb_IniCacheFind(wedata, "TerrainLights", light),
        .unitLight = Stb_IniCacheFind(wedata, "UnitLights", light),
        .day = Stb_IniCacheFind(wedata, "DayAmbience", ground),
        .night = Stb_IniCacheFind(wedata, "NightAmbience", ground),
        .sound = Stb_IniCacheFind(wedata, "SoundEnvironment", ground),
    };
    if (!env->terrainLight || !env->unitLight || !env->day || !env->night || !env->sound)
        fprintf(stderr, "w3_jassgen: UI\\WorldEditData.txt lacks tileset %s's lights, ambience or sound environment\n",
                ground);
}

void W3_JassPart(w3JassIn_t const *in, w3JassPart_t part, cstring_t eol, w3Text_t *out) {
    switch (part) {
    case JG_CONFIG: W3_Config(in, eol, out); break;
    case JG_SLOTS: W3_Slots(in, eol, out); break;
    case JG_TEAMS: W3_Teams(in, eol, out); break;
    case JG_ALLYPRI: W3_AllyPri(in, eol, out); break;
    case JG_UPGRADES: W3_Section(in, false, eol, out); break;
    case JG_TECHTREE: W3_Section(in, true, eol, out); break;
    case JG_MAIN: W3_MainEnv(in, eol, out); break;
    default: break;
    }
}

/* The line at p: its end without the line end; *next is where the next line starts. */
static uint32_t W3_LineEnd(char const *s, uint32_t size, uint32_t p, uint32_t *next) {
    uint32_t e = p;
    while (e < size && s[e] != '\n') e++;
    *next = e < size ? e + 1 : e;
    return e > p && s[e - 1] == '\r' ? e - 1 : e;
}

/* The line at p without its indent: its text in [*l, return). */
static uint32_t W3_Trim(char const *s, uint32_t size, uint32_t p, uint32_t *l, uint32_t *next) {
    uint32_t const e = W3_LineEnd(s, size, p, next);
    for (*l = p; *l < e && s[*l] == ' '; (*l)++) {}
    return e;
}

static bool W3_Starts(char const *s, uint32_t l, uint32_t e, cstring_t text) {
    size_t const n = strlen(text);
    return e - l >= n && !memcmp(s + l, text, n);
}

/* The first line from p on whose text (after its indent) is text, or starts with it when prefix; size if none. */
static uint32_t W3_FindLine(char const *s, uint32_t size, uint32_t p, cstring_t text, bool prefix) {
    for (uint32_t l, next, e; p < size; p = next)
        if (e = W3_Trim(s, size, p, &l, &next), W3_Starts(s, l, e, text) && (prefix || e - l == strlen(text))) return p;
    return size;
}

/* Past the line at p. */
static uint32_t W3_Next(char const *s, uint32_t size, uint32_t p) {
    uint32_t next;
    return p < size ? (W3_LineEnd(s, size, p, &next), next) : size;
}

/* The start of the line before p. */
static uint32_t W3_Prev(char const *s, uint32_t p) {
    for (p = p ? p - 1 : 0; p && s[p - 1] != '\n'; p--) {}
    return p;
}

static bool W3_Blank(char const *s, uint32_t size, uint32_t p) {
    uint32_t next;
    return p < size && W3_LineEnd(s, size, p, &next) == p;
}

/* A section's start: the rule line two lines above the line naming it; size when the script has none. */
static uint32_t W3_SectionAt(char const *s, uint32_t size, cstring_t word) {
    char head[W3_JASS_LINE];
    snprintf(head, sizeof(head), "//*  %s", word);
    uint32_t const h = W3_FindLine(s, size, 0, head, false);
    return h < size ? W3_Prev(s, W3_Prev(s, h)) : size;
}

bool W3_JassFind(char const *script, uint32_t size, w3JassPart_t part, uint32_t *start, uint32_t *end) {
    char head[W3_JASS_LINE];
    bool const section = w3_jass_forms[part].section;
    snprintf(head, sizeof(head), "function %s takes nothing returns nothing",
             section ? (part == JG_UPGRADES ? "InitUpgrades" : "InitTechTree") : w3_jass_forms[part].name);
    uint32_t const s = section ? W3_SectionAt(script, size, w3_jass_forms[part].name) : 0;
    uint32_t const f = W3_FindLine(script, size, s, head, false);
    if (s == size || f == size) return false;
    if (part == JG_MAIN) { /* main's environment lines, from its first line on while they are World Editor's */
        uint32_t p = W3_Next(script, size, f), k = 0, l, next;
        for (uint32_t e; p < size; p = next) {
            e = W3_Trim(script, size, p, &l, &next);
            while (k < sizeof(w3_main_env) / sizeof(*w3_main_env) && !W3_Starts(script, l, e, w3_main_env[k])) k++;
            if (k == sizeof(w3_main_env) / sizeof(*w3_main_env)) break;
        }
        return *start = W3_Next(script, size, f), *end = p, true;
    }
    uint32_t e = W3_Next(script, size, W3_FindLine(script, size, f, "endfunction", false));
    if (w3_jass_forms[part].optional && W3_Blank(script, size, e)) e = W3_Next(script, size, e); /* the blank after */
    return *start = section ? s : f, *end = e, true;
}

/* Whether the part's text in [start, end) is in World Editor's form: each line blank, a function's head or end, or
 * one of the part's statements. main's is when it starts with the camera bounds (or the weather's local). */
static bool W3_InForm(char const *s, uint32_t start, uint32_t end, w3JassPart_t part) {
    w3JassForm_t const *form = &w3_jass_forms[part];
    uint32_t l, next, e;
    if (part == JG_MAIN && (e = W3_Trim(s, end, start, &l, &next),
                            !W3_Starts(s, l, e, w3_main_env[0]) && !W3_Starts(s, l, e, w3_main_env[1])))
        return false;
    for (uint32_t p = start; p < end; p = next) {
        e = W3_Trim(s, end, p, &l, &next);
        char const *paren = memchr(s + l, '(', e - l);
        bool const head = W3_Starts(s, l, e, "function ") || W3_Starts(s, l, e, "endfunction") || W3_Starts(s, l, e, "//*");
        /* World Editor's indent and spacing: column 0 for a function's head and end and the section comments, four
         * spaces for a statement, a space after a call's parenthesis; an optimiser strips both */
        bool ok = l == e || (head ? l == p : l == p + 4 && (!paren || (paren + 1 < s + e && paren[1] == ' ')));
        if (part == JG_MAIN) ok &= !head;
        for (uint32_t k = 0; ok && !head && part != JG_MAIN && l < e; k++)
            if (k == sizeof(form->lines) / sizeof(*form->lines) || !form->lines[k]) ok = false;
            else if (W3_Starts(s, l, e, form->lines[k])) break;
        if (!ok) return false;
    }
    return true;
}

/* One change of a rewrite: [start, end) of the script becomes text (owned). */
typedef struct {
    uint32_t start, end;
    w3Text_t text;
} w3JassEdit_t;

#define W3_JASS_EDITS (JG_COUNT + 2) // changes of one rewrite: a part each, and main's two calls

/* Adds a change keeping the list in script order; changes at one place stay in the order they came. */
static void W3_Edit(w3JassEdit_t *edits, uint32_t *count, uint32_t start, uint32_t end, w3Text_t text) {
    uint32_t i = *count;
    for (; i && edits[i - 1].start > start; i--) edits[i] = edits[i - 1];
    edits[i] = (w3JassEdit_t){ start, end, text }, (*count)++;
}

/* main's call of a section's function: removed when the section is gone, added before the first of the calls World
 * Editor makes after it when the section is new. True when main changes. */
static bool W3_MainCall(char const *s, uint32_t size, uint32_t envEnd, cstring_t name, bool want, cstring_t eol,
                        w3JassEdit_t *edits, uint32_t *count) {
    char call[W3_JASS_LINE];
    snprintf(call, sizeof(call), "call %s(  )", name);
    uint32_t const main_end = W3_FindLine(s, size, envEnd, "endfunction", false);
    uint32_t const at = W3_FindLine(s, main_end, envEnd, call, false);
    if ((at < main_end) == want) return false;
    if (!want) return W3_Edit(edits, count, at, W3_Next(s, size, at), (w3Text_t){ 0 }), true;
    uint32_t before = main_end;
    FOR_LOOP(k, sizeof(w3_main_after) / sizeof(*w3_main_after))
        before = MIN(before, W3_FindLine(s, main_end, envEnd, w3_main_after[k], true));
    w3Text_t t = { 0 };
    W3_Line(&t, eol, 1, "%s", call);
    return W3_Edit(edits, count, before, before, t), true;
}

/* Past a part and the blank line after it: where an optional function following it goes; size when it is absent. */
static uint32_t W3_After(char const *s, uint32_t size, w3JassPart_t part) {
    uint32_t start, end;
    if (!W3_JassFind(s, size, part, &start, &end)) return size;
    return W3_Blank(s, size, end) ? W3_Next(s, size, end) : end;
}

w3JassResult_t W3_JassRewrite(w3JassIn_t const *in, char const *script, uint32_t size, w3Text_t *out) {
    char const *nl = memchr(script, '\n', size);
    cstring_t const eol = nl && nl > script && nl[-1] == '\r' ? "\r\n" : "\n";
    uint32_t const players = W3_SectionAt(script, size, "Players");
    w3JassEdit_t edits[W3_JASS_EDITS];
    uint32_t count = 0, start, stop, envEnd = size;
    w3JassResult_t r = { 0 };
    bool has[JG_COUNT] = { 0 };
    FOR_LOOP(part, JG_COUNT) {
        w3Text_t t = { 0 };
        bool const found = W3_JassFind(script, size, part, &start, &stop);
        W3_JassPart(in, part, eol, &t);
        has[part] = t.len > 0;
        if (part == JG_MAIN) envEnd = stop;
        uint32_t const at = w3_jass_forms[part].section ? players : W3_After(script, size, JG_TEAMS);
        if (!found && w3_jass_forms[part].optional && !t.len) continue;
        if (found ? !W3_InForm(script, start, stop, part) : !w3_jass_forms[part].optional || at == size) {
            fprintf(stderr, "w3_jassgen: war3map.j's %s is not in World Editor's form, left as it is\n", w3_jass_parts[part]);
            r.foreign |= 1u << part, W3_TextFree(&t);
            continue;
        }
        if (!found) start = stop = at;
        if (t.len == stop - start && !memcmp(t.text, script + start, t.len)) {
            W3_TextFree(&t);
            continue;
        }
        r.changed |= 1u << part, W3_Edit(edits, &count, start, stop, t);
    }
    if (r.foreign) { /* a script World Editor did not write as a whole is left as it is */
        FOR_LOOP(i, count) W3_TextFree(&edits[i].text);
        count = 0, r.changed = 0;
    } else {
        bool const up = !(r.foreign & (1u << JG_UPGRADES)) &&
                        W3_MainCall(script, size, envEnd, "InitUpgrades", has[JG_UPGRADES], eol, edits, &count);
        bool const tech = !(r.foreign & (1u << JG_TECHTREE)) &&
                          W3_MainCall(script, size, envEnd, "InitTechTree", has[JG_TECHTREE], eol, edits, &count);
        r.changed |= (up || tech) << JG_MAIN;
    }
    *out = (w3Text_t){ 0 };
    uint32_t p = 0;
    FOR_LOOP(i, count) {
        W3_Append(out, script + p, edits[i].start - p), p = edits[i].end;
        if (edits[i].text.len) W3_Append(out, edits[i].text.text, edits[i].text.len);
        W3_TextFree(&edits[i].text);
    }
    W3_Append(out, script + p, size - p);
    return r;
}
