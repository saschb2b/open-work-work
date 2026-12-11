/*
 * ed_scen.c - Scenario > Player Properties, Force Properties, Ally Priorities, Techtree, Ability and Upgrade Properties
 * (docs/editor/scenario.md): World Editor 1.29.2's Scenario dialog on war3map.w3i, its Players, Forces and Ally
 * Priorities pages here, its Techtree, Abilities and Upgrades pages in ed_scen_tech.c. The dialog works on copies of
 * the map's files (ed_props.c's edCopies_t) that Cancel drops; OK rewrites war3map.j's World Editor parts and makes one
 * edit (CMD_PROPS), none when nothing changed. A controller given to an empty slot adds the player (w3_scenario.c: its
 * name in war3map.wts, a start location where it has none, a place in the first force), None takes it out of the map
 * with its start locations.
 */
#include "ed_scen.h"
#include "ed_dialogkeys.h"
#include "common/mapinfo.h"
#include "games/warcraft-3/common/player_colors.h"
#include "games/warcraft-3/common/w3_scenario.h"
#include <limits.h>

#define ED_SC_TAB_PAD 12.0f   // pixels; a page tab's room beside its text, as Map Properties' (ed_props.c)
#define ED_SC_COLUMNS 6       // the Players page's columns: number, name, colour, race, controller, fixed start
#define ED_SC_NUMBER 12       // bytes; a slot's number as its column shows it, room for any uint32_t
#define ED_SC_INDENT "    "   // a player's indent under its force in the Forces page's tree

/* The Forces page's columns, in [SD_Forces]' label order: the war3map.w3i force flag each checkbox holds. */
static uint32_t const ed_sc_flags[ED_FORCE_FLAGS] = {
    allied_force_1,
    allied_victory,
    share_vision,
    share_unit_control,
    share_advanced_unit_control,
};

/* The Players page's column headings, in its columns' order. */
static edScenString_t const ed_sc_heads[ED_SC_COLUMNS] = { C_NUMBER, C_NAME, C_COLOR, C_RACE, C_CONTROL, C_FIXEDLOC };

edScen_t ed_sc;

/* ------------------------------------------------------------------------------------------------ the parts */

struct nk_rect Ed_SC(edScenPart_t p) {
    edRect_t const r = eds.parts[p];
    return nk_rect((float)r.x, (float)r.y, (float)r.w, (float)r.h);
}


static void Ed_SCPut(struct nk_rect r) { Ed_Put(r.x, r.y, r.w, r.h); }

/* A label at r, at least its text wide and a label high where the layout gives no size (as ed_props.c's). */
void Ed_SCLabel(struct nk_rect r, cstring_t text) {
    r.w = MAX(r.w, Ed_TextWidth(text)), r.h = r.h ? r.h : (float)ed.lay[LAY_LABEL].height;
    Ed_SCPut(r);
    nk_label(ed.nk, text, NK_TEXT_LEFT);
}

/* A checkbox on bit flag of flags at r, greyed while it cannot be used; true when it was clicked and could be. */
bool Ed_SCCheck(struct nk_rect r, cstring_t text, uint32_t *flags, uint32_t flag, bool can) {
    unsigned int bits = *flags;
    r.w = MAX(r.w, Ed_TextWidth(text) + ED_CHECK_W), r.h = r.h ? r.h : (float)ed.lay[LAY_LABEL].height;
    Ed_SCPut(r);
    if (!can) Ed_Grey(true);
    bool const hit = nk_checkbox_flags_label(ed.nk, text, &bits, flag) && can;
    if (!can) Ed_Grey(false);
    if (hit) *flags = bits;
    return hit;
}

bool Ed_SCButton(struct nk_rect r, cstring_t text, bool can) {
    Ed_SCPut(r);
    if (!can) Ed_Grey(true);
    bool const hit = nk_button_label(ed.nk, text) && can;
    if (!can) Ed_Grey(false);
    return hit;
}

/* A drop-down at r, greyed while it cannot be used; the row picked, else -1. */
int32_t Ed_SCMenu(struct nk_rect r, cstring_t const *names, uint32_t count, uint32_t chosen, bool can) {
    if (!can) Ed_Grey(true);
    int32_t const hit = Ed_Combo(r, names, count, chosen);
    if (!can) Ed_Grey(false);
    return can ? hit : -1;
}

/* A player's colour box at r (common/player_colors.h; TODO: World Editor draws the player's TeamColor texture). */
static void Ed_SCColor(struct nk_rect r, uint32_t number) {
    uint32_t const rgb = WC3_PlayerColorRGB(number);
    struct nk_rect const s = nk_layout_space_rect_to_screen(ed.nk, r);
    nk_fill_rect(nk_window_get_canvas(ed.nk), s, 0, nk_rgb((int)(rgb >> 16), (int)(rgb >> 8 & 0xFF), (int)(rgb & 0xFF)));
}

/* The map's player of a number, NULL for an empty slot. */
static w3iPlayer_t *Ed_SCPlayer(w3iFile_t *w, uint32_t number) {
    FOR_EACH_ARRAY(w3iPlayer_t, p, w->playerList) if (p->number == number) return p;
    return NULL;
}

/* ------------------------------------------------------------------------------------------------ the edit */

/* The dialog goes down; its copies go with it. */
static void Ed_ScenClose(void) {
    Ed_WorkClose(&ed_sc.work);
    ed.dialog = DLG_NONE;
}

/* A player's name field as war3map.wts gives it, as it opened. */
static void Ed_SCName(uint32_t number) {
    w3iPlayer_t const *p = Ed_SCPlayer(ed_sc.work.w3i, number);
    snprintf(ed_sc.names[number], ED_MAX_STRING, "%s", p ? W3_TextOf(ed_sc.work.wts, p->name) : "");
    memcpy(ed_sc.shown[number], ed_sc.names[number], ED_MAX_STRING);
}

/* The dialog on a page with copies of the map's files; the first player chosen on Ally Priorities, every player on
 * the pages that list them. */
static void Ed_ScenOpen(edScenPage_t page) {
    memset(&ed_sc, 0, sizeof(ed_sc));
    ed_sc.page = page, ed_sc.renaming = ed_sc.force = ed_sc.moving = -1;
    if (!Ed_WorkOpen(&ed_sc.work) || !ed_sc.work.w3i) return Ed_ScenClose();
    FOR_LOOP(n, MAP_WIDE_PLAYER_SLOTS) Ed_SCName(n);
    FOR_EACH_ARRAY(w3iPlayer_t, p, ed_sc.work.w3i->playerList) ed_sc.players |= 1u << p->number;
    ed_sc.ally = ARRAY_COUNT(ed_sc.work.w3i->playerList) ? ed_sc.work.w3i->playerList[0].number : 0;
    ed.dialog = DLG_SCENARIO;
}

void Ed_CmdPlayers(void) { Ed_ScenOpen(SPAGE_PLAYERS); }
void Ed_CmdForces(void) { Ed_ScenOpen(SPAGE_FORCES); }
void Ed_CmdAllyPriorities(void) { Ed_ScenOpen(SPAGE_ALLYPRI); }
void Ed_CmdTechtree(void) { Ed_ScenOpen(SPAGE_TECHTREE); }
void Ed_CmdAbilities(void) { Ed_ScenOpen(SPAGE_ABILITIES); }
void Ed_CmdUpgrades(void) { Ed_ScenOpen(SPAGE_UPGRADES); }

/* The force being renamed takes its field's text (a war3map.wts entry, a new one where its name was empty). */
static bool Ed_SCRenamed(void) {
    w3iFile_t *w = ed_sc.work.w3i;
    int32_t const f = ed_sc.renaming;
    ed_sc.renaming = -1;
    if (f < 0 || (uint32_t)f >= ARRAY_COUNT(w->forces)) return true;
    cstring_t const was = W3_TextOf(ed_sc.work.wts, w->forces[f].name);
    return !strcmp(ed_sc.force_name, was) || W3_SetText(&w->forces[f].name, ed_sc.work.wts, ed_sc.force_name);
}

/* OK: the names that changed go into war3map.wts, and the copies make the edit. */
static void Ed_ScenOK(void) {
    w3iFile_t *w = ed_sc.work.w3i;
    bool ok = Ed_SCRenamed();
    FOR_EACH_ARRAY(w3iPlayer_t, p, w->playerList)
        if (p->number < MAP_WIDE_PLAYER_SLOTS && strcmp(ed_sc.names[p->number], ed_sc.shown[p->number]))
            ok &= W3_SetText(&p->name, ed_sc.work.wts, ed_sc.names[p->number]);
    if (!ok) return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for the map's names");
    if (Ed_WorkOK(&ed_sc.work, S_SCENARIOPROPS)) Ed_ScenClose();
}

/* ------------------------------------------------------------------------------------------------ Players */

/* A controller menu entry for a slot: an empty slot's controller becomes the player's, a user's, computer's, neutral
 * or rescuable one's changes, and None takes the player out (its name field empties). A new player is Human (TODO:
 * World Editor 1.29.2's race for one is not compared), named WESTRING_PLAYER and its number, a start location placed
 * beside the others where none stands for it (W3_PlaceStart). */
static void Ed_SCControl(w3iFile_t *w, uint32_t number, uint32_t control) {
    w3iPlayer_t *p = Ed_SCPlayer(w, number);
    unitsFile_t *units = ed_sc.work.units;
    if (control == ED_CONTROLS - 1) {
        if (p) W3_RemovePlayer(w, units, number), ed_sc.players &= ~(1u << number);
    } else if (p) {
        p->type = control + 1;
    } else {
        w3UnitSite_t site = { .w3e = ed.doc.w3e, .subver = units ? units->subver : 0 };
        bool const sited = W3_UnitSiteOf(&edu.tables, W3_START_LOCATION, &site);
        if (!sited) fprintf(stderr, "editor: the unit tables lack the start location; player %u gets none\n", number);
        w3NewPlayer_t const n = { number, control + 1, 1, eds.text[C_PLAYER], sited ? &site : NULL };
        if (W3_AddPlayer(w, ed_sc.work.wts, units, &n)) ed_sc.players |= 1u << number;
        else Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "player %u was not added", number);
    }
    Ed_SCName(number);
}

/* Players: a row per player slot of the map (12, or 24 in a map numbering its neutrals from 24): its number, name,
 * colour, race, controller and fixed start location, the columns NumberW and on wide, SeparationX apart, below their
 * headings. An empty slot's controller is None and its other fields are greyed. */
static void Ed_PagePlayers(w3iFile_t *w) {
    edRect_t const base = eds.parts[SC_PL_BASE];
    cstring_t races[ED_PLAYER_RACES], controls[ED_CONTROLS];
    float x[ED_SC_COLUMNS];
    FOR_LOOP(i, ED_PLAYER_RACES) races[i] = eds.text[C_RACE_SELECTABLE + i];
    FOR_LOOP(i, ED_CONTROLS) controls[i] = eds.text[C_CTRL_USER + i];
    FOR_LOOP(i, ED_SC_COLUMNS) {
        x[i] = i ? x[i - 1] + Ed_SCV(SCV_NUMBER_W + i - 1) + Ed_SCV(SCV_SEP) : (float)base.x;
        Ed_SCLabel(nk_rect(x[i], (float)base.y, Ed_SCV(SCV_NUMBER_W + i), 0), eds.text[ed_sc_heads[i]]);
    }
    FOR_LOOP(n, MIN(W3_NeutralSlot(w), MAP_WIDE_PLAYER_SLOTS)) {
        char number[ED_SC_NUMBER];
        float const y = (float)base.y + Ed_SCV(SCV_SLOT_Y) + (float)n * Ed_SCV(SCV_SLOT_H);
        w3iPlayer_t *p = Ed_SCPlayer(w, n);
        snprintf(number, sizeof(number), "%u", n + 1);
        Ed_SCLabel(nk_rect(x[0], y + Ed_SCV(SCV_NUMBER_Y), Ed_SCV(SCV_NUMBER_W), 0), number);
        Ed_Put(x[1], y + Ed_SCV(SCV_NAME_Y), Ed_SCV(SCV_NAME_W), Ed_SCV(SCV_NAME_H));
        if (!p) Ed_Grey(true);
        nk_edit_string_zero_terminated(ed.nk, p ? NK_EDIT_FIELD : NK_EDIT_READ_ONLY, ed_sc.names[n], ED_MAX_STRING, NULL);
        if (!p) Ed_FieldMark(FIELD_READONLY), Ed_Grey(false);
        Ed_SCColor(nk_rect(x[2], y + Ed_SCV(SCV_COLOR_Y), Ed_SCV(SCV_COLOR_W), Ed_SCV(SCV_COLOR_H)), n);
        struct nk_rect const race = nk_rect(x[3], y + Ed_SCV(SCV_RACE_Y), Ed_SCV(SCV_RACE_W), Ed_SCV(SCV_RACE_H));
        int32_t hit = Ed_SCMenu(race, races, ED_PLAYER_RACES, p ? MIN(p->race, ED_PLAYER_RACES - 1) : 0, p != NULL);
        if (hit >= 0) p->race = (uint32_t)hit;
        struct nk_rect const ctl = nk_rect(x[4], y + Ed_SCV(SCV_CONTROL_Y), Ed_SCV(SCV_CONTROL_W), Ed_SCV(SCV_CONTROL_H));
        uint32_t const cur = p && p->type >= 1 && p->type < ED_CONTROLS ? p->type - 1 : ED_CONTROLS - 1;
        if ((hit = Ed_SCMenu(ctl, controls, ED_CONTROLS, cur, true)) >= 0 && (uint32_t)hit != cur)
            Ed_SCControl(w, n, (uint32_t)hit);
        uint32_t flags = p ? p->flags : 0;
        struct nk_rect const fix = nk_rect(x[5] + Ed_SCV(SCV_FIXED_X), y + Ed_SCV(SCV_FIXED_Y), 0, 0);
        if (Ed_SCCheck(fix, "", &flags, fixed_start_position, p != NULL)) p->flags = flags;
    }
}

/* ------------------------------------------------------------------------------------------------ Forces */

/* A click on a force in the tree: the player chosen there moves into it, and it becomes the chosen force. */
static void Ed_SCForceClick(w3iFile_t *w, uint32_t f) {
    if (ed_sc.renaming >= 0 && ed_sc.renaming != (int32_t)f && !Ed_SCRenamed())
        Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for a force's name");
    if (ed_sc.moving >= 0) W3_SetForce(w, (uint32_t)ed_sc.moving, f), ed_sc.moving = -1;
    ed_sc.force = (int32_t)f;
}

/* Whether the button went up over a row of the tree (its place, taken before the row was drawn) while a player is
 * chosen: the end of a drag that began with the press that chose the player. */
static bool Ed_SCDropped(struct nk_rect row) {
    struct nk_input const *in = &ed.nk->input;
    return ed_sc.moving >= 0 && nk_input_is_mouse_released(in, NK_BUTTON_LEFT) && nk_window_is_hovered(ed.nk) && nk_input_is_mouse_hovering_rect(in, row);
}

/* The tree: each force, its players under it. A player is dragged into a force as in World Editor: pressed, and let
 * go over the force's row or over a row of one of its players. By clicks too: one on a player chooses it, one on a
 * force then moves it there. The move is made after the rows are drawn: it changes which rows there are. */
static void Ed_SCTree(w3iFile_t *w, bool custom) {
    int32_t drop = -1;
    Ed_SCPut(Ed_SC(SC_FO_TREE));
    if (!nk_group_begin(ed.nk, "forcetree", NK_WINDOW_BORDER)) return;
    nk_layout_row_dynamic(ed.nk, (float)ed.lay[LAY_LABEL].height, 1);
    FOR_LOOP(f, ARRAY_COUNT(w->forces)) {
        cstring_t const name = ed_sc.renaming == (int32_t)f ? ed_sc.force_name : W3_TextOf(ed_sc.work.wts, w->forces[f].name);
        bool const sel = ed_sc.force == (int32_t)f; /* a click toggles the row: what it answers differs */
        struct nk_rect row = nk_widget_bounds(ed.nk);
        if (nk_select_label(ed.nk, Ed_SCRow(name), NK_TEXT_LEFT, sel) != sel && custom) Ed_SCForceClick(w, f);
        if (custom && Ed_SCDropped(row)) drop = (int32_t)f;
        FOR_EACH_ARRAY(w3iPlayer_t, p, w->playerList) {
            char line[ED_MAX_STRING + sizeof(ED_SC_INDENT)];
            if (!((w->forces[f].players >> p->number) & 1) || p->number >= MAP_WIDE_PLAYER_SLOTS) continue;
            snprintf(line, sizeof(line), ED_SC_INDENT "%s", ed_sc.names[p->number]);
            row = nk_widget_bounds(ed.nk);
            if (nk_select_label(ed.nk, line, NK_TEXT_LEFT, ed_sc.moving == (int32_t)p->number) && custom)
                ed_sc.moving = (int32_t)p->number;
            /* let go on its own row, the player stays chosen: that was a click */
            if (custom && ed_sc.moving != (int32_t)p->number && Ed_SCDropped(row)) drop = (int32_t)f;
        }
    }
    nk_group_end(ed.nk);
    if (drop >= 0) Ed_SCForceClick(w, (uint32_t)drop);
}

/* Forces: Use Custom Forces and Fixed Player Settings, the tree, Add, Remove (an empty force, while another stays:
 * WESTRING_ERROR_CANTREMOVEFORCE's rule, the button greyed otherwise) and Rename (the chosen force's name becomes a
 * field), and each force's flags under the columns' headings, LabelW apart. TODO: what World Editor does to the
 * forces when custom forces are turned off is not compared; they stay as they are. */
static void Ed_PageForces(w3iFile_t *w) {
    edRect_t const pane = eds.parts[SC_PANE];
    struct nk_rect const g = Ed_SC(SC_FO_GROUP), nm = Ed_SC(SC_FO_NAME);
    float const lw = Ed_SCV(SCV_FO_LABEL_W), lh = Ed_SCV(SCV_FO_LINE_H);
    Ed_SCCheck(Ed_SC(SC_FO_CUSTOM), eds.text[C_CUSTOMFORCES], &w->flags, use_custom_forces, true);
    bool const custom = w->flags & use_custom_forces;
    bool const chosen = ed_sc.force >= 0 && (uint32_t)ed_sc.force < ARRAY_COUNT(w->forces);
    Ed_SCCheck(Ed_SC(SC_FO_FIXED), eds.text[C_CUSTOMPLAYERS], &w->flags, fixed_player_setting_for_custom_forces, custom);
    Ed_SCTree(w, custom);
    if (Ed_SCButton(Ed_SC(SC_FO_ADD), eds.text[C_FORCE_ADD], custom)) {
        if (W3_AddForce(w, ed_sc.work.wts, eds.text[C_FORCE])) ed_sc.force = (int32_t)ARRAY_COUNT(w->forces) - 1;
        else Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for a force");
    }
    bool const empty = chosen && ARRAY_COUNT(w->forces) > 1 && !W3_ForceMembers(w, &w->forces[ed_sc.force]);
    if (Ed_SCButton(Ed_SC(SC_FO_REMOVE), eds.text[C_FORCE_REMOVE], custom && empty))
        ed_sc.renaming = -1, W3_RemoveForce(w, (uint32_t)ed_sc.force), ed_sc.force = -1;
    if (Ed_SCButton(Ed_SC(SC_FO_RENAME), eds.text[C_FORCE_RENAME], custom && chosen && ed_sc.renaming < 0)) {
        snprintf(ed_sc.force_name, sizeof(ed_sc.force_name), "%s", W3_TextOf(ed_sc.work.wts, w->forces[ed_sc.force].name));
        ed_sc.renaming = ed_sc.force;
    }
    FOR_LOOP(k, ED_FORCE_FLAGS) {
        Ed_Put((float)pane.x + Ed_SCV(SCV_FO_LABEL_X) + (float)k * lw, (float)pane.y + Ed_SCV(SCV_FO_LABEL_Y), lw,
               Ed_SCV(SCV_FO_LABEL_H));
        nk_label_wrap(ed.nk, eds.text[C_ALLIED + k]);
    }
    Ed_SCPut(g);
    if (!nk_group_begin(ed.nk, "forceflags", NK_WINDOW_BORDER)) return;
    nk_layout_space_begin(ed.nk, NK_STATIC, MAX(1, ARRAY_COUNT(w->forces)) * lh, INT_MAX);
    FOR_LOOP(f, ARRAY_COUNT(w->forces)) {
        float const y = (float)f * lh;
        Ed_Put(nm.x, y + nm.y, nm.w, nm.h);
        if (ed_sc.renaming == (int32_t)f)
            nk_edit_string_zero_terminated(ed.nk, NK_EDIT_FIELD, ed_sc.force_name, ED_MAX_STRING, NULL);
        else nk_label(ed.nk, W3_TextOf(ed_sc.work.wts, w->forces[f].name), NK_TEXT_LEFT);
        FOR_LOOP(k, ED_FORCE_FLAGS) {
            struct nk_rect const r = nk_rect(Ed_SCV(SCV_FO_CHECK_X) + (float)k * lw, y + Ed_SCV(SCV_FO_CHECK_Y), 0, 0);
            Ed_SCCheck(r, "", &w->forces[f].flags, ed_sc_flags[k], custom);
        }
    }
    nk_layout_space_end(ed.nk);
    nk_group_end(ed.nk);
}

/* ------------------------------------------------------------------------------------------------ Ally Priorities */

/* Ally Priorities: Modify Ally Priorities (turning it off clears every priority; TODO: World Editor asks first,
 * WESTRING_WARNING_REVERTINGALLYPRI), the map's players, and for the chosen one a slot per other player: its colour,
 * name and priority (war3map.w3i's low and high masks; a player in both shows low, which war3map.j takes). TODO: the
 * slot's Icon part holds an image of World Editor's code; it is left empty. */
static void Ed_PageAllyPri(w3iFile_t *w) {
    cstring_t const pri[ED_PRIORITIES] = { eds.text[C_PRI_NONE], eds.text[C_PRI_LOW], eds.text[C_PRI_HIGH] };
    struct nk_rect const base = Ed_SC(SC_AP_BASE), col = Ed_SC(SC_AP_COLOR), nm = Ed_SC(SC_AP_NAME);
    struct nk_rect const menu = Ed_SC(SC_AP_MENU);
    if (Ed_SCCheck(Ed_SC(SC_AP_CUSTOM), eds.text[C_ALLYPRI_CUSTOM], &w->flags, modify_ally_priorities, true) &&
        !(w->flags & modify_ally_priorities))
        FOR_EACH_ARRAY(w3iPlayer_t, p, w->playerList) p->allyLow = p->allyHigh = 0;
    bool const custom = w->flags & modify_ally_priorities;
    Ed_SCLabel(Ed_SC(SC_AP_LABEL), eds.text[C_PLAYERS]);
    Ed_SCPut(Ed_SC(SC_AP_LIST));
    if (nk_group_begin(ed.nk, "allyplayers", NK_WINDOW_BORDER)) {
        nk_layout_row_dynamic(ed.nk, (float)ed.lay[LAY_LABEL].height, 1);
        FOR_EACH_ARRAY(w3iPlayer_t, p, w->playerList) {
            if (p->number >= MAP_WIDE_PLAYER_SLOTS) continue;
            if (nk_select_label(ed.nk, Ed_SCRow(ed_sc.names[p->number]), NK_TEXT_LEFT, ed_sc.ally == p->number))
                ed_sc.ally = p->number;
        }
        nk_group_end(ed.nk);
    }
    w3iPlayer_t *me = Ed_SCPlayer(w, ed_sc.ally);
    uint32_t slot = 0;
    if (!me) return;
    FOR_EACH_ARRAY(w3iPlayer_t, q, w->playerList) {
        uint32_t const bit = 1u << q->number;
        if (q == me || q->number >= MAP_WIDE_PLAYER_SLOTS) continue;
        float const y = base.y + (float)slot++ * Ed_SCV(SCV_AP_SLOT_H);
        Ed_SCColor(nk_rect(base.x + col.x, y + col.y, col.w, col.h), q->number);
        Ed_SCLabel(nk_rect(base.x + nm.x, y + nm.y, nm.w, nm.h), ed_sc.names[q->number]);
        uint32_t const cur = me->allyLow & bit ? 1 : me->allyHigh & bit ? 2 : 0;
        int32_t const hit = Ed_SCMenu(nk_rect(base.x + menu.x, y + menu.y, menu.w, menu.h), pri, ED_PRIORITIES, cur,
                                      custom);
        if (hit >= 0) me->allyLow = hit == 1 ? me->allyLow | bit : me->allyLow & ~bit;
        if (hit >= 0) me->allyHigh = hit == 2 ? me->allyHigh | bit : me->allyHigh & ~bit;
    }
}

/* ------------------------------------------------------------------------------------------------ the dialog */

/* The page tabs along Tabs_Pos, as Map Properties' (ed_props.c's Ed_Tabs: TODO there on the editor's wider font). */
static void Ed_SCTabs(void) {
    struct nk_rect const tabs = Ed_SC(SC_TABS), pane = Ed_SC(SC_PANE);
    struct nk_rect const frame = nk_rect(tabs.x, pane.y, tabs.w, tabs.y + tabs.h - pane.y);
    float x = tabs.x, total = 0;
    FOR_LOOP(p, SPAGE_COUNT) total += Ed_TextWidth(eds.text[C_TAB_PLAYERS + p]) + 2 * ED_SC_TAB_PAD;
    nk_stroke_rect(nk_window_get_canvas(ed.nk), nk_layout_space_rect_to_screen(ed.nk, frame), 0, 1,
                   ed.nk->style.window.border_color);
    FOR_LOOP(p, SPAGE_COUNT) {
        cstring_t const text = eds.text[C_TAB_PLAYERS + p];
        float const w = total > tabs.w ? tabs.w / SPAGE_COUNT : Ed_TextWidth(text) + 2 * ED_SC_TAB_PAD;
        Ed_Put(x, tabs.y, w, pane.y - tabs.y);
        if (nk_select_label(ed.nk, text, NK_TEXT_CENTERED, ed_sc.page == p)) ed_sc.page = p;
        x += w;
    }
}

/* The dialog, a frame of it: the tabs, the page, Reset (WESTRING_SCENARIO_RESET with the page's name; TODO: World
 * Editor's defaults for each page are its code's; greyed), OK and Cancel. */
void Ed_ScenFrame(void) {
    edRect_t const *dlg = &eds.parts[SC_DLG];
    float const w = (float)dlg->w, h = (float)dlg->h;
    w3iFile_t *map = ed_sc.work.w3i;
    char reset[3 * ED_MAX_STRING]; /* the reset text around the tab's name: three strings of ED_MAX_STRING always fit */
    bool const shown = Ed_DialogBegin("scenario", Ed_Text(S_SCENARIOPROPS), w, h);
    if (shown) {
        Ed_SCTabs();
        if (ed_sc.page == SPAGE_PLAYERS) Ed_PagePlayers(map);
        else if (ed_sc.page == SPAGE_FORCES) Ed_PageForces(map);
        else if (ed_sc.page == SPAGE_ALLYPRI) Ed_PageAllyPri(map);
        else if (ed_sc.page == SPAGE_UPGRADES) Ed_PageUpgrades(map);
        else Ed_PageTech(map, ed_sc.page == SPAGE_ABILITIES);
        cstring_t const tab = eds.text[C_TAB_PLAYERS + ed_sc.page], at = strstr(eds.text[C_RESET], "%s");
        if (at) snprintf(reset, sizeof(reset), "%.*s%s%s", (int)(at - eds.text[C_RESET]), eds.text[C_RESET], tab, at + 2);
        else snprintf(reset, sizeof(reset), "%s", eds.text[C_RESET]);
        Ed_SCButton(Ed_SC(SC_RESET), reset, false);
        int const ok = Ed_Buttons(w, h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        if (ok == 0) Ed_ScenOK();
        else if (ok == 1) Ed_ScenClose();
    }
    Ed_DialogEnd(shown);
}
