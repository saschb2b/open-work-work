/*
 * ed_testmap.c - Test Map's options and their pop-over (ed_testmap.h, docs/editor/test-map-options.md). The slots
 * come up as the game seats a test without them (g_spawn.c's G_ResolveMapPlayers): the first User slot is the user,
 * on a map without fixed player settings one Random computer takes the next slot that can play. Exactly one slot is
 * the user: making another slot the user makes the old one a computer, and the user's own Control does not step, so
 * no choice of the pop-over is a test the game refuses. A slot's Team, Color, Handicap and AI Difficulty come up as the
 * lobby seats it (game_setup.c's GameSetup_DefaultTeamForSlot): each slot its own team unless the map's forces fix
 * them, its own colour, 100% and Normal; once one changes, every slot goes to the game as a long word (w3_testmap.h).
 */
#include "ed_testmap.h"
#include "ed_local.h"
#include "ed_fit.h"
#include "ed_tools.h"
#include "ed_unit.h"
#include "common/mapinfo.h"
#include "games/warcraft-3/common/w3_testmap.h"
#include "games/warcraft-3/common/difficulty.h"
#include <stdio.h>
#include <string.h>

#define ED_TM_NAME 140.0f   // pixels; a slot's name column, "Player 10 (Light Blue)" at the UI font
#define ED_TM_STEP 96.0f    // pixels; a stepper's value between its arrows, "Night Elf" and "Computer" with room
#define ED_TM_TEAM 64.0f    // pixels; Team's value, "Team 12"
#define ED_TM_HCAP 44.0f    // pixels; Handicap's value, "100%"
#define ED_TM_DIFF 72.0f    // pixels; AI Difficulty's value, "Insane" and "Normal" with room
#define ED_TM_ARROW 20.0f   // pixels; a stepper's arrow, and the toolbar's arrow beside Test Map
#define ED_TM_ROW 24.0f     // pixels; a row of the pop-over
#define ED_TM_PILL 84.0f    // pixels; a Game Speed choice
#define ED_TM_SPEED_DEF 2   // speed; the game's own without the switch, Fast (g_game_speed.c's sv_game_speed "2")
#define ED_TM_RACES 5       // playerRace_t values a slot can take: Random, then Human to Night Elf
#define ED_TM_SPEEDS 3      // the game's speeds, Slow to Fast (g_game_speed.c)
#define ED_TM_HCAPS 6       // handicaps a slot steps through: 50% to 100% by 10, the lobby's HandicapPopupMenu rows
#define ED_TM_DIFF_DEF 1    // place in wc3_ai_ranks; Normal, as the lobby seats a computer
#define ED_TM_COLS 7        // the pop-over's columns: a slot's name, then six steppers

/* World Editor's strings of the pop-over: the AI Editor's Test Configuration, the races and the game speeds. */
typedef enum {
    TM_TITLE, TM_PLAYERS, TM_SLOT, TM_CONTROL, TM_RACE,
    TM_NONE, TM_COMPUTER, TM_USER,                  /* by w3TestControl_t */
    TM_RANDOM, TM_HUMAN, TM_ORC, TM_UNDEAD, TM_NIGHTELF, /* by playerRace_t */
    TM_SPEED, TM_SLOW, TM_NORMAL, TM_FAST,          /* Slow to Fast by the game's speed */
    TM_OPTIONS, TM_SHOWMAP, TM_NOVICDEF,
    TM_TEAM, TM_COLOR, TM_HANDICAP, TM_AIDIFF, TM_TEAMNUM,
    TM_EASY, TM_AINORMAL, TM_INSANE,                /* by wc3AiDifficulty_t */
    TM_HARD, TM_MASTER,                             /* and our own levels, the last one without a World Editor string */
    TM_COLOR_00,                                    /* WESTRING_UNITCOLOR_00 on, a player colour each */
    TM_COUNT = TM_COLOR_00 + W3_TEST_SLOTS
} edTmText_t;

static cstring_t const ed_tm_keys[TM_COUNT] = {
    [TM_TITLE] = "WESTRING_AITAB_TESTCONFIG",
    [TM_PLAYERS] = "WESTRING_AIE_TC_PLAYERS",
    [TM_SLOT] = "WESTRING_AIE_TC_P_SLOT",
    [TM_CONTROL] = "WESTRING_AIE_TC_P_CONTROL",
    [TM_RACE] = "WESTRING_AIE_TC_P_RACE",
    [TM_NONE] = "WESTRING_AIE_CONTROL_NONE",
    [TM_COMPUTER] = "WESTRING_AIE_CONTROL_COMPUTER",
    [TM_USER] = "WESTRING_AIE_CONTROL_USER",
    [TM_RANDOM] = "WESTRING_AIE_RACE_RANDOM",
    [TM_HUMAN] = "WESTRING_RACE_HUMAN",
    [TM_ORC] = "WESTRING_RACE_ORC",
    [TM_UNDEAD] = "WESTRING_RACE_UNDEAD",
    [TM_NIGHTELF] = "WESTRING_RACE_NIGHTELF",
    [TM_SPEED] = "WESTRING_AIE_TC_GAMESPEED",
    [TM_SLOW] = "WESTRING_GAMESPEED_SLOW",
    [TM_NORMAL] = "WESTRING_GAMESPEED_NORMAL",
    [TM_FAST] = "WESTRING_GAMESPEED_FAST",
    [TM_OPTIONS] = "WESTRING_AIE_TC_GAMEOPTIONS",
    [TM_SHOWMAP] = "WESTRING_AIE_TC_SHOWMAP",
    [TM_NOVICDEF] = "WESTRING_AIE_TC_NOVICDEF",
    [TM_TEAM] = "WESTRING_AIE_TC_P_TEAM",
    [TM_COLOR] = "WESTRING_AIE_TC_P_COLOR",
    [TM_HANDICAP] = "WESTRING_AIE_TC_P_HANDICAP",
    [TM_AIDIFF] = "WESTRING_AIE_TC_P_AIDIFF",
    [TM_TEAMNUM] = "WESTRING_AIE_TEAM",
    [TM_EASY] = "WESTRING_AIE_AIDIFF_EASY",
    [TM_AINORMAL] = "WESTRING_AIE_AIDIFF_NORMAL",
    [TM_INSANE] = "WESTRING_AIE_AIDIFF_HARD",
    [TM_HARD] = "WESTRING_GAMEDIFFICULTY_HARD", /* a campaign's; the AI's Hard one is called Insane */
};

/* The steppers' value widths, by column after the name: Control, Race, Team, Color, Handicap, AI Difficulty. */
static float const ed_tm_steps[ED_TM_COLS - 1] = { ED_TM_STEP, ED_TM_STEP, ED_TM_TEAM, ED_TM_STEP, ED_TM_HCAP, ED_TM_DIFF };

static cstring_t const ed_tm_speeds[ED_TM_SPEEDS] = { "0", "1", "2" }; /* sv_game_speed's values */

/* The options of the open map, set up again when another map opens; the arguments point into it. */
static struct {
    char text[TM_COUNT][ED_MAX_STRING];
    PATHSTR map;                                  /* the map the slots were set up for */
    bool slot[MAP_WIDE_PLAYER_SLOTS];             /* the map's player of that number can play: a User or a computer */
    uint8_t control[MAP_WIDE_PLAYER_SLOTS];       /* w3TestControl_t */
    uint8_t race[MAP_WIDE_PLAYER_SLOTS];          /* playerRace_t */
    uint8_t team[MAP_WIDE_PLAYER_SLOTS];          /* from 0 */
    uint8_t color[MAP_WIDE_PLAYER_SLOTS];         /* a player colour, from 0 */
    uint8_t hcap[MAP_WIDE_PLAYER_SLOTS];          /* the handicap's step: 50% + 10% each */
    uint8_t diff[MAP_WIDE_PLAYER_SLOTS];          /* the AI level's place in wc3_ai_ranks, weakest first */
    uint32_t count;                               /* numbers up to the last slot */
    uint32_t teams;                               /* teams a slot steps through; 0 when the map's forces fix them */
    uint32_t speed;
    nk_bool reveal, novicdef;
    bool custom;                                  /* a slot was changed: the players' switch goes to the game */
    bool full;                                    /* a Team, Color, Handicap or AI Difficulty too: long words */
    bool open;
    struct nk_rect anchor;                        /* the toolbar's arrow, which the pop-over hangs from */
    char players[MAP_WIDE_PLAYER_SLOTS * 16 + 1]; /* W3_TEST_PLAYERS' value, "c4:23:23:100:2," a slot at most */
} edtm;

/* At the editor's start: the strings, and the options as a test without them plays (they last the session). */
void Ed_LoadTestMap(stbIniCache_t const *strings) {
    memset(&edtm, 0, sizeof(edtm));
    edtm.speed = ED_TM_SPEED_DEF;
    FOR_LOOP(i, TM_MASTER) Ed_Resolve(strings, ed_tm_keys[i], edtm.text[i]);
    snprintf(edtm.text[TM_MASTER], sizeof(edtm.text[TM_MASTER]), "Master");
    FOR_LOOP(c, W3_TEST_SLOTS) {
        char key[ED_MAX_STRING];
        snprintf(key, sizeof(key), "WESTRING_UNITCOLOR_%02u", c);
        Ed_Resolve(strings, key, edtm.text[TM_COLOR_00 + c]);
    }
    if (!strstr(edtm.text[TM_TEAMNUM], "%d"))
        fprintf(stderr, "editor: %s \"%s\" has no %%d for the team's number; it shows after it\n", ed_tm_keys[TM_TEAMNUM],
                edtm.text[TM_TEAMNUM]);
}

/* A team's name, WESTRING_AIE_TEAM's "Team %d" with its number from 1, into out (ED_MAX_STRING bytes); the string's
 * %d is replaced rather than handed to printf as a format. */
static cstring_t Ed_TMTeamName(uint32_t team, char *out) {
    cstring_t const fmt = edtm.text[TM_TEAMNUM], at = strstr(fmt, "%d");
    int const n = at ? snprintf(out, ED_MAX_STRING, "%.*s%u%s", (int)(at - fmt), fmt, team + 1, at + 2)
                     : snprintf(out, ED_MAX_STRING, "%s %u", fmt, team + 1);
    if (n >= ED_MAX_STRING) fprintf(stderr, "editor: team name \"%s\" cut at %d bytes\n", out, ED_MAX_STRING - 1);
    return out;
}

/* The force of the map's that holds player number, as the lobby groups slots by force; 0 when none does. */
static uint8_t Ed_TMForce(w3iFile_t const *w3i, uint32_t number) {
    FOR_LOOP(f, ARRAY_COUNT(w3i->forces)) if (w3i->forces[f].players & (1u << number)) return (uint8_t)f;
    return 0;
}

/* The slots as the game seats a test without the switch (G_ResolveMapPlayers), for the map that is open. */
static void Ed_TMReset(void) {
    w3iFile_t const *w3i = ed.doc.w3i;
    bool const adjustable = w3i && !(w3i->flags & fixed_player_setting_for_custom_forces);
    bool user = false, opponent = adjustable, users[MAP_WIDE_PLAYER_SLOTS] = { false }; /* the map's User slots */
    snprintf(edtm.map, sizeof(edtm.map), "%s", ed.doc.path);
    memset(edtm.slot, 0, sizeof(edtm.slot)), memset(edtm.control, 0, sizeof(edtm.control));
    memset(edtm.race, 0, sizeof(edtm.race));
    edtm.count = 0, edtm.teams = 0, edtm.custom = edtm.full = false;
    if (w3i) FOR_EACH_ARRAY(w3iPlayer_t, p, w3i->playerList) {
        if (p->number >= MAP_WIDE_PLAYER_SLOTS || (p->type != kPlayerTypeHuman && p->type != kPlayerTypeComputer)) continue;
        edtm.slot[p->number] = true, users[p->number] = p->type == kPlayerTypeHuman;
        edtm.count = MAX(edtm.count, p->number + 1);
        edtm.race[p->number] = (uint8_t)(adjustable || p->race >= ED_TM_RACES ? kPlayerRaceNone : p->race);
        edtm.team[p->number] = Ed_TMForce(w3i, p->number), edtm.color[p->number] = (uint8_t)p->number;
        edtm.hcap[p->number] = ED_TM_HCAPS - 1, edtm.diff[p->number] = ED_TM_DIFF_DEF;
    }
    /* the lobby's teams are the players' own unless the map groups its slots by its forces (g_game_options.c's
     * G_LobbyChoosesTeams): then each slot its own, in order */
    if (w3i && (!(w3i->flags & use_custom_forces) || (w3i->flags & melee_map)))
        FOR_LOOP(i, edtm.count) if (edtm.slot[i]) edtm.team[i] = (uint8_t)edtm.teams++;
    FOR_LOOP(i, edtm.count) {
        bool const human = users[i];
        if (human && !user) user = true, edtm.control[i] = W3_TEST_USER;
        else if (edtm.slot[i] && (human || adjustable) && opponent) opponent = false, edtm.control[i] = W3_TEST_COMPUTER;
        else if (edtm.slot[i] && !human && !adjustable) edtm.control[i] = W3_TEST_COMPUTER; /* fixed: kept as authored */
    }
    if (!user) edtm.count = 0; /* no User slot: the game seats the test its own way, the pop-over shows no slots */
}

/* The options follow the open map. */
static void Ed_TMSync(void) {
    if (strcmp(edtm.map, ed.doc.path)) Ed_TMReset();
}

static void Ed_TMSet(cstring_t *out, uint32_t *n, cstring_t name, cstring_t value) {
    out[(*n)++] = "+set", out[(*n)++] = name, out[(*n)++] = value;
}

uint32_t Ed_TestMapArgs(cstring_t *out) {
    uint32_t n = 0;
    size_t len = 0;
    Ed_TMSync();
    FOR_LOOP(i, edtm.custom || edtm.full ? edtm.count : 0) {
        len += (size_t)snprintf(edtm.players + len, sizeof(edtm.players) - len, "%s%c%u", i ? "," : "",
                                W3_TEST_CONTROLS[edtm.slot[i] ? edtm.control[i] : W3_TEST_NONE], edtm.race[i]);
        if (edtm.full && edtm.slot[i])
            len += (size_t)snprintf(edtm.players + len, sizeof(edtm.players) - len, ":%u:%u:%u:%u", edtm.team[i],
                                    edtm.color[i], 50u + 10u * edtm.hcap[i], wc3_ai_ranks[edtm.diff[i]]);
    }
    if (len) Ed_TMSet(out, &n, W3_TEST_PLAYERS, edtm.players);
    if (edtm.speed != ED_TM_SPEED_DEF) Ed_TMSet(out, &n, W3_TEST_SPEED, ed_tm_speeds[edtm.speed]);
    if (edtm.reveal) Ed_TMSet(out, &n, W3_TEST_REVEAL, "1");
    if (edtm.novicdef) Ed_TMSet(out, &n, W3_TEST_NOVICDEF, "1");
    n += Ed_PrefsTestArgs(out + n); /* Preferences > Test Map (ed_prefs.c) */
    Ed_TMSet(out, &n, W3_TEST_LOG, "1"); /* the Play tab's DisplayText lines (ed_playlog.c) */
    return n;
}

bool Ed_TestMapShown(void) { return edtm.open; }
void Ed_TestMapClose(void) { edtm.open = false; }
void Ed_TestMapOpen(void) { edtm.open = ed.doc.open; }

void Ed_TestMapButton(bool can) {
    struct nk_context *nk = ed.nk;
    nk_layout_row_push(nk, ED_TM_ARROW);
    edtm.anchor = nk_widget_bounds(nk);
    if (!can) {
        nk_spacing(nk, 1);
        return;
    }
    if (nk_widget_is_hovered(nk)) Ed_Tooltip(edtm.text[TM_TITLE]);
    if (nk_button_symbol(nk, edtm.open ? NK_SYMBOL_TRIANGLE_UP : NK_SYMBOL_TRIANGLE_DOWN)) {
        if (edtm.open) Ed_TestMapClose();
        else Ed_TestMapOpen();
    }
}

/* A value between two arrows, its middle a button that steps on too; the arrows step it back and on among count
 * values. Without can, the value alone, greyed. True when it changed. */
static bool Ed_TMStepper(uint8_t *value, uint32_t count, cstring_t text, bool can) {
    struct nk_context *nk = ed.nk;
    uint8_t const old = *value;
    if (!can) {
        /* empty labels, not nk_spacing: a spacing that ends the row allocates the next one, a blank row under it */
        nk_label(nk, "", NK_TEXT_LEFT), nk_label_colored(nk, text, NK_TEXT_CENTERED, Edp_Theme()->text_disabled);
        nk_label(nk, "", NK_TEXT_LEFT);
        return false;
    }
    if (nk_button_symbol(nk, NK_SYMBOL_TRIANGLE_LEFT)) *value = (uint8_t)((*value + count - 1) % count);
    if (nk_button_label(nk, text)) *value = (uint8_t)((*value + 1) % count);
    if (nk_button_symbol(nk, NK_SYMBOL_TRIANGLE_RIGHT)) *value = (uint8_t)((*value + 1) % count);
    return *value != old;
}

/* One slot: its name, Control and Race, then Team (greyed where the map's forces fix it), Color, Handicap and AI
 * Difficulty (a computer's only). A slot made the user takes the place of the old one, which plays on as a computer. */
static void Ed_TMSlot(uint32_t i) {
    struct nk_context *nk = ed.nk;
    char name[ED_MAX_STRING];
    bool const user = edtm.control[i] == W3_TEST_USER;
    nk_label(nk, edu.players[i][0] ? edu.players[i] : (snprintf(name, sizeof(name), "%u", i + 1), name), NK_TEXT_LEFT);
    if (Ed_TMStepper(&edtm.control[i], W3_TEST_CONTROL_COUNT, edtm.text[TM_NONE + edtm.control[i]], !user)) {
        edtm.custom = true;
        FOR_LOOP(o, edtm.count)
            if (o != i && edtm.control[i] == W3_TEST_USER && edtm.control[o] == W3_TEST_USER) edtm.control[o] = W3_TEST_COMPUTER;
    }
    edtm.custom |= Ed_TMStepper(&edtm.race[i], ED_TM_RACES, edtm.text[TM_RANDOM + edtm.race[i]], true);
    edtm.full |= Ed_TMStepper(&edtm.team[i], MAX(edtm.teams, 1u), Ed_TMTeamName(edtm.team[i], name), edtm.teams > 0);
    edtm.full |= Ed_TMStepper(&edtm.color[i], W3_TEST_SLOTS, edtm.text[TM_COLOR_00 + edtm.color[i]], true);
    snprintf(name, sizeof(name), "%u%%", 50u + 10u * edtm.hcap[i]);
    edtm.full |= Ed_TMStepper(&edtm.hcap[i], ED_TM_HCAPS, name, true);
    bool const cpu = edtm.control[i] == W3_TEST_COMPUTER;
    edtm.full |= Ed_TMStepper(&edtm.diff[i], WC3_AI_DIFFICULTY_COUNT, edtm.text[TM_EASY + wc3_ai_ranks[edtm.diff[i]]], cpu);
}

/* The pop-over's width: the name, each stepper with its arrows, the gaps between the columns and the padding. */
static float Ed_TMWidth(void) {
    struct nk_style_window const *w = &ed.nk->style.window;
    float width = ED_TM_NAME + 2 * w->padding.x + (1 + 3 * (ED_TM_COLS - 1) - 1) * w->spacing.x;
    FOR_LOOP(c, ED_TM_COLS - 1) width += ed_tm_steps[c] + 2 * ED_TM_ARROW;
    return width + 4.0f; /* the border's pixels on both sides */
}

/* The pop-over's rows: the slots under their heads, Game Speed's three choices, the two options. */
static void Ed_TMRows(void) {
    struct nk_context *nk = ed.nk;
    static edTmText_t const heads[ED_TM_COLS] = { TM_SLOT, TM_CONTROL, TM_RACE, TM_TEAM, TM_COLOR, TM_HANDICAP, TM_AIDIFF };
    float cols[1 + 3 * (ED_TM_COLS - 1)] = { ED_TM_NAME }, head[ED_TM_COLS] = { ED_TM_NAME };
    FOR_LOOP(c, ED_TM_COLS - 1) {
        cols[1 + 3 * c] = cols[3 + 3 * c] = ED_TM_ARROW, cols[2 + 3 * c] = ed_tm_steps[c];
        head[1 + c] = ed_tm_steps[c] + 2 * ED_TM_ARROW + 2 * nk->style.window.spacing.x; /* over its stepper */
    }
    nk_layout_row_dynamic(nk, ED_TM_ROW, 1);
    nk_label(nk, edtm.text[TM_PLAYERS], NK_TEXT_LEFT);
    nk_layout_row(nk, NK_STATIC, ED_TM_ROW, ED_TM_COLS, head);
    FOR_LOOP(c, ED_TM_COLS) nk_label_colored(nk, edtm.text[heads[c]], c ? NK_TEXT_CENTERED : NK_TEXT_LEFT, Edp_Theme()->text_muted);
    FOR_LOOP(i, edtm.count) {
        if (!edtm.slot[i]) continue;
        nk_layout_row(nk, NK_STATIC, ED_TM_ROW, 1 + 3 * (ED_TM_COLS - 1), cols);
        Ed_TMSlot(i);
    }
    nk_layout_row_dynamic(nk, ED_TM_ROW, 1);
    nk_label(nk, edtm.text[TM_SPEED], NK_TEXT_LEFT);
    nk_layout_row_static(nk, ED_TM_ROW, (int)ED_TM_PILL, ED_TM_SPEEDS);
    FOR_LOOP(s, ED_TM_SPEEDS) if (Edp_ButtonPill(nk, edtm.text[TM_SLOW + s], edtm.speed == s)) edtm.speed = s;
    nk_layout_row_dynamic(nk, ED_TM_ROW, 1);
    nk_label(nk, edtm.text[TM_OPTIONS], NK_TEXT_LEFT);
    nk_checkbox_label(nk, edtm.text[TM_SHOWMAP], &edtm.reveal);
    nk_checkbox_label(nk, edtm.text[TM_NOVICDEF], &edtm.novicdef);
}

void Ed_TestMapFrame(void) {
    struct nk_context *nk = ed.nk;
    if (edtm.open && !ed.doc.open) Ed_TestMapClose();
    if (!edtm.open) return;
    Ed_TMSync();
    uint32_t rows = 7;
    FOR_LOOP(i, edtm.count) rows += edtm.slot[i];
    float const pad = nk->style.window.padding.y, gap = nk->style.window.spacing.y;
    float const w = MIN(Ed_TMWidth(), (float)ed.window.width), y = edtm.anchor.y + edtm.anchor.h + 2.0f;
    float const x = MAX(0.0f, edtm.anchor.x + edtm.anchor.w - w);
    float const want = rows * (ED_TM_ROW + gap) + 2 * pad + 4.0f, room = (float)ed.window.height - y - 8.0f;
    struct nk_rect const r = nk_rect(x, y, w, MIN(want, room));
    /* Nuklear draws a scrollbar whether or not the rows fit: only a window too short for them gets one */
    if (nk_begin(nk, "ed_testmap", r, NK_WINDOW_BORDER | (want <= room ? NK_WINDOW_NO_SCROLLBAR : 0))) {
        nk_window_set_focus(nk, "ed_testmap"); /* above the docks it hangs over */
        Ed_TMRows();
    }
    nk_end(nk);
    /* a press outside it closes it, as a drop-down closes; ed_escape.c keeps that press from the map */
    bool const out = !nk_input_is_mouse_hovering_rect(&nk->input, r) && !nk_input_is_mouse_hovering_rect(&nk->input, edtm.anchor);
    if (out && nk_input_is_mouse_pressed(&nk->input, NK_BUTTON_LEFT)) Ed_TestMapClose();
}
