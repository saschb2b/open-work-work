/*
 * test_editor_scen.c - the map editor's Scenario dialog (games/warcraft-3/editor/ed_scen.c, ed_scen_tech.c,
 * ed_scen_data.c, docs/editor/scenario.md) with test_editor.h's hand, the player and force edits it makes
 * (games/warcraft-3/common/w3_scenario.c) and war3map.j's World Editor parts it rewrites (w3_jassgen.c). The fixture
 * data (resources-src/EditorData) moves every number of [ScenarioDialog] and [SD_*] off retail's (by 2 in Reign of
 * Chaos, 4 in The Frozen Throne), tags each string with its edition (-R, -X) and lists abilities and upgrades of its
 * own, The Frozen Throne's AXtf and RXtf among them. The pathing map's war3map.w3i is the codec map's: players 0
 * (war3map.wts entry 10, two lines), 2 (a Computer, entry 11, empty) and 4 (entry 12, "Red"), a start location of the
 * absent player 1, forces "Force 1" (0 and 2) and "Force 2" (4), flags 0x8C04, and a war3map.j World Editor did not
 * write. Launch-scenario.w3m has three players and a war3map.j in World Editor's form (tools/wc3fixturegen.py scenario,
 * edited by maptool -scenario).
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "editor/edp_theme.h"
#include "games/warcraft-3/editor/ed_scen.h"
#include "games/warcraft-3/common/w3_jassgen.h"
#include "games/warcraft-3/common/w3_scenario.h"

#define TS_TEXTS 4 // edition texts TS_T keeps at once: a step names at most this many
#define TS_SCENARIO "Maps\\Launch-scenario.w3m" /* the map with a World Editor war3map.j (wc3fixturegen.py scenario) */

/* The edition a mouse test runs in: its fs_expansion, the letter its strings end in, the pathing map. */
static bool TS_NoAbility(uint32_t id) { return (void)id, false; }

static struct {
    cstring_t expansion;
    char tag;
    cstring_t map, saved;
} const ts_editions[] = {
    { "0", 'R', TE_PATHING, "Maps\\Doc\\Scenario.w3m" },
    { "1", 'X', TE_PATHING_TFT, "Maps\\Doc\\Scenario.w3x" },
};

static uint32_t ts_ed; /* the edition of the running mouse test */

/* A fixture text of the running edition: text with each # the edition's letter. */
static cstring_t TS_T(cstring_t text) {
    static char out[TS_TEXTS][ED_MAX_STRING];
    static uint32_t next;
    char *s = out[next++ % TS_TEXTS], *at = s;
    snprintf(s, ED_MAX_STRING, "%s", text);
    while ((at = strchr(at, '#'))) *at = ts_editions[ts_ed].tag;
    return s;
}

/* The first text of the frame that is text (TE_Find gives the last): a list's row before a popup's or a group's. */
static teText_t const *TS_First(cstring_t text) {
    FOR_LOOP(i, te.num_texts) if (!strcmp(te.texts[i].text, text)) return &te.texts[i];
    return NULL;
}

static bool TS_ClickFirst(cstring_t text) {
    teText_t const *t = TS_First(text);
    if (!t) return false;
    TE_Down(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2), te.release = true;
    return true;
}

static uint32_t TS_Count(cstring_t text) {
    uint32_t n = 0;
    FOR_LOOP(i, te.num_texts) n += !strcmp(te.texts[i].text, text);
    return n;
}

/* A click on the checkbox of a list row: the row's label (the last text drawn that is label, part lab of the row) and
 * the checkbox part's place in the row, dx further right. */
static bool TS_ClickRowCheck(cstring_t label, edScenPart_t lab, struct nk_rect check, float dx) {
    teText_t const *t = TE_Find(label);
    if (!t) return false;
    float const x = t->rect.x - (float)eds.parts[lab].x + check.x + dx, y = t->rect.y - (float)eds.parts[lab].y + check.y;
    TE_Down(x + ED_CHECK_W / 2, y + (float)ed.lay[LAY_LABEL].height / 2), te.release = true;
    return true;
}

/* The last text drawn that label starts with, as much of it as a tab or a button shows: the editor's font is wider
 * than World Editor's, so Nuklear cuts the texts of the parts the layout sizes (ed_props.c's Ed_Tabs TODO). */
static teText_t const *TS_Part(cstring_t label) {
    for (uint32_t i = te.num_texts; i-- > 0;) {
        teText_t const *t = &te.texts[i];
        size_t const n = strlen(t->text);
        if (n >= 3 && !strncmp(label, t->text, n)) return t;
    }
    return NULL;
}

static bool TS_Tab(cstring_t label) {
    teText_t const *t = TS_Part(label);
    return t && (TE_Down(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2), te.release = true, true);
}

static bool TS_GreyPart(cstring_t label) {
    teText_t const *t = TS_Part(label);
    struct nk_color const g = Edp_Theme()->text_disabled;
    return t && t->color.r == g.r && t->color.g == g.g && t->color.b == g.b;
}

static w3iPlayer_t const *TS_Player(w3iFile_t const *w, uint32_t number) {
    FOR_EACH_ARRAY(w3iPlayer_t, p, w->playerList) if (p->number == number) return p;
    return NULL;
}

static cstring_t TS_Text(cstring_t name) {
    w3MapFile_t const *f = W3Map_Find(&ed.doc.map, "war3map.wts");
    return W3_TextOf(f ? f->data : NULL, name);
}

static blobFile_t const *TS_Script(void) {
    w3MapFile_t const *f = W3Map_Find(&ed.doc.map, "war3map.j");
    return f ? f->data : NULL;
}

static uint8_t *ts_script; /* war3map.j as the map opened, TS_Keep's */
static uint32_t ts_script_size;

/* The open map's war3map.j kept, to compare with TS_Kept: whether the script is still as it was kept. */
static bool TS_Keep(void) {
    blobFile_t const *j = TS_Script();
    free(ts_script), ts_script = NULL;
    if (!j || !(ts_script = calloc(1, ARRAY_COUNT(j->bytes) + 1))) return false; /* NUL-terminated: strstr reads it */
    memcpy(ts_script, j->bytes, ts_script_size = ARRAY_COUNT(j->bytes));
    return true;
}

static bool TS_Kept(void) {
    blobFile_t const *j = TS_Script();
    return j && ts_script && ARRAY_COUNT(j->bytes) == ts_script_size && !memcmp(j->bytes, ts_script, ts_script_size);
}

/* Each edition's parts from its [ScenarioDialog] and [SD_*] sections with the page's origin (Pane_Pos) added, the
 * numbers they give, the strings (a value naming another key resolved), and the abilities and upgrades of
 * AbilityData.slk and UpgradeData.slk named from their profile files. */
TEST(editor, scenario_data_follows_the_edition) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init(NULL));
    T_ASSERT(eds.parts[SC_DLG].w == 496 && eds.parts[SC_DLG].h == 677);
    T_ASSERT(eds.parts[SC_PANE].x == 7 && eds.parts[SC_PANE].y == 27);
    T_ASSERT(eds.parts[SC_FO_ADD].x == 7 + 7 && eds.parts[SC_FO_ADD].y == 27 + 287 && eds.parts[SC_FO_ADD].w == 92);
    T_ASSERT(eds.parts[SC_TT_CHECK].x == 242 && eds.parts[SC_TT_CHECK].y == 7); /* a row's: no page origin */
    T_ASSERT(eds.values[SCV_SLOT_H] == 21 && eds.values[SCV_FO_LABEL_W] == 48 && eds.values[SCV_UP_INDENT] == 12);
    T_STREQ(eds.text[C_TAB_PLAYERS], "Spieler-R");
    T_STREQ(eds.text[C_CTRL_NEUTRAL], "Neutral-R");
    T_STREQ(eds.text[C_RESET], "%s auf Vorgabe zurücksetzen-R");
    T_STREQ(Ed_Text(S_SCENARIOPROPS), "Szenario-Eigenschaften-R");
    T_STREQ(Ed_Text(S_MENU_PLAYERPROPS), "Spieler-Eigenschaften-R ...");
    T_EQ(ARRAY_COUNT(eds.abilities), 7u); /* the table's last is AHhb, the game fixtures' Holy Light */
    edTechRow_t const *a = eds.abilities;
    T_ASSERT(a[0].b.value == MAKEFOURCC('A', 'X', 'h', 'b') && !strcmp(a[0].b.text, "Heilen-R") && a[0].shown);
    T_STREQ(a[0].b.icon, "ReplaceableTextures\\CommandButtons\\BTNTestAXhb-R.blp");
    T_ASSERT(a[1].type == 1 && a[2].race == 0 && !a[2].shown && a[3].race == 1 && a[4].race == ED_SCEN_RACES - 1);
    T_ASSERT(a[5].type == 2 && a[5].race == ED_SCEN_RACES - 1);
    T_ASSERT(Ed_IsAbility(MAKEFOURCC('A', 'X', 'o', 'r')) && !Ed_IsAbility(MAKEFOURCC('h', 'X', 'f', 't')));
    T_EQ(ARRAY_COUNT(eds.upgrades), 3u);
    T_ASSERT(eds.upgrades[0].levels == 3 && !strcmp(eds.upgrades[0].names, "Eisenschwerter-R,Stahlschwerter-R,"
                                                                             "Mithrilschwerter-R"));
    T_ASSERT(eds.upgrades[1].race == 1 && eds.upgrades[1].levels == 1);
    T_ASSERT(eds.upgrades[2].race == 0 && eds.upgrades[2].levels == 3 && !eds.upgrades[2].tft);
    T_STREQ(eds.upgrades[2].names, "Schmiedekunst-R"); /* Rhme: one name for its three levels */
    ex.Shutdown();

    Cvar_Set("fs_expansion", "1");
    T_ASSERT(ex.Init(NULL));
    T_ASSERT(eds.parts[SC_DLG].w == 498 && eds.parts[SC_PANE].x == 9 && eds.values[SCV_SLOT_H] == 20);
    T_STREQ(eds.text[C_TAB_FORCES], "Streitmächte-X");
    T_ASSERT(ARRAY_COUNT(eds.abilities) == 8 && eds.abilities[6].tft && !strcmp(eds.abilities[6].b.text, "Mondlicht-X"));
    T_ASSERT(ARRAY_COUNT(eds.upgrades) == 4 && !eds.upgrades[2].tft);
    T_ASSERT(eds.upgrades[3].tft && eds.upgrades[3].levels == 2); /* RXtf, after Rhme */
    ex.Shutdown();
    Cvar_Set("fs_expansion", "0");
}

/* TS_StepEdit's Techtree, Upgrades and Ally Priorities pages (stages 18 to 28). */
static void TS_StepTech(w3iFile_t const *w) {
    uint32_t const hxft = MAKEFOURCC('h', 'X', 'f', 't'), rxhw = MAKEFOURCC('R', 'X', 'h', 'w');
    switch (te.stage) {
    case 18:
        if (!TE_Find(TS_T("Eigenen Technologie-Baum verwenden-#"))) break;
        T_ASSERT(TE_Find(TS_T("Mensch-#")) && TE_Find(TS_T("Einheiten-#")) && TS_Part(TS_T("Nahkampf-#")));
        T_ASSERT(TE_Find(TS_T("Fußvolk-#")) && TE_Grey(TS_T("Alle Spieler auswählen-#")));
        if (TE_Click(TS_T("Eigenen Technologie-Baum verwenden-#"))) te.stage++;
        break;
    case 19:
        if (!(w->flags & use_custom_techtree) || TE_Grey(TS_T("Alle Spieler auswählen-#"))) break;
        if (TS_ClickRowCheck(TS_T("Fußvolk-#"), SC_TT_NAME, Ed_SC(SC_TT_CHECK), 0)) te.stage++;
        break;
    case 20: {
        bool off = false;
        FOR_EACH_ARRAY(w3iTech_t, t, w->techs) off |= t->id == hxft && (t->players & 0x17) == 0x17;
        if (off && TS_Tab(TS_T("Ausbaustufen-#"))) te.stage++;
        break;
    }
    case 21:
        if (!TE_Find(TS_T("Eigene Ausbaustufen verwenden-#"))) break;
        T_ASSERT(TE_Find(TS_T("Eisenschwerter-#")) && TE_Find(TS_T("Mithrilschwerter-#")));
        T_ASSERT(!ts_ed == !TE_Find(TS_T("Fackeln-#"))); /* The Frozen Throne's upgrade */
        if (TE_Click(TS_T("Eigene Ausbaustufen verwenden-#"))) te.stage++;
        break;
    case 22: if (w->flags & use_custom_upgrades && TS_ClickFirst(TS_T("Verfügbar-#"))) te.stage++; break;
    case 23: if (TE_Click(TS_T("Erforscht-#"))) te.stage++; break;
    case 24: {
        bool done = false;
        FOR_EACH_ARRAY(w3iUpgrade_t, u, w->upgrades) done |= u->id == rxhw && u->level == 0 && u->avail == 2;
        if (done && TS_Tab(TS_T("Verbündete-Prioritäten-#"))) te.stage++;
        break;
    }
    case 25:
        if (!TE_Find(TS_T("Eigene Verbündete-Prioritäten-#"))) break;
        T_ASSERT(TE_Find(TS_T("Niedrig-#")) && TE_Grey(TS_T("Niedrig-#"))); /* player 1's low priority of player 2 */
        if (TE_Click(TS_T("Eigene Verbündete-Prioritäten-#"))) te.stage++;
        break;
    case 26:
        if (!(w->flags & modify_ally_priorities) || TE_Grey(TS_T("Niedrig-#"))) break;
        T_EQ(TS_Player(w, 0)->allyLow, 1u << 1); /* the map's, kept when the flag is turned on */
        if (TS_ClickFirst(TS_T("Keine-#"))) te.stage++;
        break;
    case 27: if (TE_Click(TS_T("Hoch-#"))) te.stage++; break;
    case 28:
        if (!(TS_Player(w, 0)->allyHigh & 1u << 2)) break;
        if (TE_Click(TS_T("OK-#"))) te.stage++;
        break;
    }
}

/* By mouse and keyboard in each edition, every page once: Players gives the empty slot 2 a Computer (a player named
 * Spieler 2 at the start location the map has for it) and renames Red; Forces turns custom forces on, adds a force,
 * moves player 2 into it (Force 2's mask held its bit), gives it allied victory and a new name; Techtree makes the
 * Footman unavailable, Upgrades the first level of Weapons researched and Ally Priorities slot 3 a high priority of
 * player 1's. OK is one edit named Scenario Properties; the map's war3map.j is not World Editor's, so it stays as it
 * is and the status says so. Undo takes the map back to its bytes, Redo brings the edit again, and quitting asks to
 * save it. */
static void TS_StepEdit(void) {
    w3iFile_t const *w = ed_sc.work.w3i ? ed_sc.work.w3i : ed.doc.w3i;
    switch (te.stage) {
    case 0: if (ed.doc.open && TS_Keep() && TE_Click(TS_T("Szenario-#"))) te.stage++; break;
    case 1: if (TE_Click(TS_T("Spieler-Eigenschaften-# ..."))) te.stage++; break;
    case 2:
        if (!TE_Find(TS_T("Spieler-Name-#"))) break;
        T_ASSERT(TE_Find(TS_T("Szenario-Eigenschaften-#")) && TE_Find("Red") && TE_Find("12"));
        T_EQ(TS_Count(TS_T("Nichts-#")), ts_ed ? 21u : 9u); /* the empty slots': 24 in a 1.29 map (6072) */
        T_ASSERT(TS_GreyPart(TS_T("Spieler-# auf Vorgabe zurücksetzen-#")));
        if (TS_ClickFirst(TS_T("Nichts-#"))) te.stage++;
        break;
    case 3: if (TE_Click(TS_T("Computer-#"))) te.stage++; break;
    case 4: {
        w3iPlayer_t const *p = TS_Player(w, 1);
        if (!p || !TE_Find(TS_T("Spieler-# 2"))) break;
        unitsFile_t const *units = ed.doc.place[LAYER_UNITS];
        dooUnit_t const *start = NULL;
        FOR_EACH_ARRAY(dooUnit_t, u, units->units) if (u->id == W3_START_LOCATION && u->player == 1) start = u;
        T_ASSERT(p->type == 2 && p->race == 1 && ARRAY_COUNT(w->playerList) == 4 && start);
        T_ASSERT(start && p->start[0] == start->pos[0] && p->start[1] == start->pos[1]); /* the map's, no new one */
        T_EQ(ARRAY_COUNT(ed_sc.work.units->units), ARRAY_COUNT(units->units));
        T_ASSERT(ed.doc.count == 0 && ARRAY_COUNT(ed.doc.w3i->playerList) == 3); /* nothing before OK */
        if (TE_Click("Red")) te.stage++;
        break;
    }
    case 5: TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 6: TE_Type(TS_T("Blau-#")), te.stage++; break;
    case 7: if (TE_Find(TS_T("Blau-#")) && TS_Tab(TS_T("Streitmächte-#"))) te.stage++; break;
    case 8:
        if (!TS_Part(TS_T("Streitmacht hinzufügen-#"))) break;
        T_ASSERT(TS_GreyPart(TS_T("Streitmacht hinzufügen-#")) && TE_Find("Force 2"));
        T_ASSERT(TE_Find(TS_T("    Spieler-# 2")) && !TE_Find(TS_T("    Blau-#"))); /* Force 2 held player 2's bit */
        if (TE_Click(TS_T("Eigene Streitmächte verwenden-#"))) te.stage++;
        break;
    case 9:
        if (!(w->flags & use_custom_forces) || TS_GreyPart(TS_T("Streitmacht hinzufügen-#"))) break;
        T_ASSERT(TS_GreyPart(TS_T("Streitmacht löschen-#"))); /* no force chosen */
        if (TS_Tab(TS_T("Streitmacht hinzufügen-#"))) te.stage++;
        break;
    case 10:
        if (ARRAY_COUNT(w->forces) != 3 || !TE_Find(TS_T("Streitmacht-# 3"))) break;
        T_ASSERT(!TS_GreyPart(TS_T("Streitmacht löschen-#"))); /* the new force is chosen and empty */
        if (TE_Click(TS_T("    Spieler-# 2"))) te.stage++;
        break;
    case 11: if (ed_sc.moving == 1 && TS_ClickFirst(TS_T("Streitmacht-# 3"))) te.stage++; break;
    case 12:
        if (!(w->forces[2].players & 1u << 1)) break;
        T_ASSERT(!(w->forces[1].players & 1u << 1) && ed_sc.moving < 0 && ed_sc.force == 2);
        T_ASSERT(TS_GreyPart(TS_T("Streitmacht löschen-#"))); /* it holds a player now */
        if (TS_ClickRowCheck(TS_T("Streitmacht-# 3"), SC_FO_NAME, nk_rect(Ed_SCV(SCV_FO_CHECK_X),
                             Ed_SCV(SCV_FO_CHECK_Y), 0, 0), Ed_SCV(SCV_FO_LABEL_W)))
            te.stage++;
        break;
    case 13: if (w->forces[2].flags == allied_victory && TS_Tab(TS_T("Streitmacht umbenennen-#"))) te.stage++; break;
    case 14: if (ed_sc.renaming == 2 && TE_Click(TS_T("Streitmacht-# 3"))) te.stage++; break; /* its field */
    case 15: TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 16: TE_Type(TS_T("Bündnis-#")), te.stage++; break;
    case 17: if (TE_Find(TS_T("Bündnis-#")) && TS_Tab(TS_T("Technologie-Baum-#"))) te.stage++; break;
    default: TS_StepTech(w); break;
    case 29: {
        if (ed.dialog != DLG_NONE) break;
        w3iFile_t const *d = ed.doc.w3i;
        edCmd_t const *cmd = Ed_UndoCmd();
        T_ASSERT(ed.doc.count == 1 && cmd && cmd->kind == CMD_PROPS);
        T_ASSERT(ARRAY_COUNT(d->playerList) == 4 && TS_Player(d, 1)->type == 2);
        T_STREQ(TS_Text(TS_Player(d, 1)->name), TS_T("Spieler-# 2"));
        T_STREQ(TS_Text(TS_Player(d, 4)->name), TS_T("Blau-#"));
        T_ASSERT(ARRAY_COUNT(d->forces) == 3 && d->forces[2].players == 1u << 1 && d->forces[2].flags == allied_victory);
        T_STREQ(TS_Text(d->forces[2].name), TS_T("Bündnis-#"));
        uint32_t const on = use_custom_forces | use_custom_techtree | use_custom_upgrades | modify_ally_priorities;
        T_EQ(d->flags, (0x8C04u & ~melee_map) | on); /* custom forces end the melee map, in the same edit (ed_melee.c) */
        T_ASSERT(TS_Player(d, 0)->allyHigh == 1u << 2 && TS_Player(d, 0)->allyLow == 1u << 1);
        T_ASSERT(TS_Kept()); /* not World Editor's: left as it was */
        T_ASSERT(strstr(ed.status, TS_T("Eigener Skript-Code-#")) != NULL);
        if (TE_Click(TS_T("Bearbeiten-#"))) te.stage++;
        break;
    }
    case 30: if (TE_Click(TS_T("Rückgängig-#: Szenario-Eigenschaften-#"))) te.stage++; break;
    case 31:
        if (ed.doc.done) break;
        T_ASSERT(ARRAY_COUNT(ed.doc.w3i->playerList) == 3 && ARRAY_COUNT(ed.doc.w3i->forces) == 2);
        T_EQ(ed.doc.w3i->flags, 0x8C04u);
        TE_RemoveSaved(ts_editions[ts_ed].saved);
        T_ASSERT(Ed_SaveAs(ts_editions[ts_ed].saved));
        T_ASSERT(TE_SameAs(ts_editions[ts_ed].saved, ts_editions[ts_ed].map));
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    case 32:
        if (!ed.doc.done) break;
        T_ASSERT(ARRAY_COUNT(ed.doc.w3i->playerList) == 4 && ARRAY_COUNT(ed.doc.w3i->forces) == 3);
        TE_RemoveSaved(ts_editions[ts_ed].saved);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    case 33: if (TE_Click(TS_T("Nein-#"))) te.stage++; break; /* the redone edit is not saved */
    }
}

TEST(editor, scenario_pages_edit_the_map_as_one_edit) {
    FOR_LOOP(e, 2) {
        TE_Begin(TS_StepEdit);
        Cvar_Set("fs_expansion", ts_editions[e].expansion);
        ts_ed = e;
        TE_Run(ts_editions[e].map);
        T_EQ(te.stage, 34u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* Cancel drops a player the dialog added; OK with nothing changed is no edit. */
static void TS_StepCancel(void) {
    switch (te.stage) {
    case 0: if (ed.doc.open && TE_Click(TS_T("Szenario-#"))) te.stage++; break;
    case 1: if (TE_Click(TS_T("Spieler-Eigenschaften-# ..."))) te.stage++; break;
    case 2: if (TE_Find(TS_T("Spieler-Name-#")) && TS_ClickFirst(TS_T("Nichts-#"))) te.stage++; break;
    case 3: if (TE_Click(TS_T("Benutzer-#"))) te.stage++; break;
    case 4: if (TE_Find(TS_T("Spieler-# 2")) && TE_Click(TS_T("Abbrechen-#"))) te.stage++; break;
    case 5:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(ed.doc.count == 0 && ARRAY_COUNT(ed.doc.w3i->playerList) == 3 && !Ed_Dirty());
        if (TE_Click(TS_T("Szenario-#"))) te.stage++;
        break;
    case 6: if (TE_Click(TS_T("Streitmacht-Eigenschaften-# ..."))) te.stage++; break;
    case 7: if (TS_Part(TS_T("Streitmacht hinzufügen-#")) && TE_Click(TS_T("OK-#"))) te.stage++; break;
    case 8:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(ed.doc.count == 0 && !Ed_Dirty());
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, scenario_cancel_and_unchanged_ok_make_no_edit) {
    FOR_LOOP(e, 2) {
        TE_Begin(TS_StepCancel);
        Cvar_Set("fs_expansion", ts_editions[e].expansion);
        ts_ed = e;
        TE_Run(ts_editions[e].map);
        T_EQ(te.stage, 9u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* A copy of the document's war3map.j, NUL-terminated for strstr; NULL without one. The caller frees it. */
static char *TS_ScriptText(void) {
    blobFile_t const *j = TS_Script();
    char *s = j ? calloc(1, ARRAY_COUNT(j->bytes) + 1) : NULL;
    if (s) memcpy(s, j->bytes, ARRAY_COUNT(j->bytes));
    return s;
}

/* On a map whose war3map.j World Editor wrote, OK rewrites its World Editor parts in the same edit: player 3 set to
 * None goes from the map, its start location with it, and from config's, the player functions' and the teams' lines;
 * main's environment lines are the edition's data's. The script window, open the while, shows the rewritten script:
 * typing in it after OK keeps the rewrite (a window still holding the old text would put it back). Undo of the typing
 * and of the edit puts the script back byte for byte. */
static void TS_StepScript(void) {
    char *s = NULL;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !TS_Script() || !TS_Keep()) break;
        T_ASSERT(strstr((char const *)ts_script, "call SetPlayers( 3 )") != NULL);
        TE_Key(SDLK_F4, 0), te.stage++; /* the script window */
        break;
    case 1: if (TE_Drawn("endfunction") && TE_Click(TS_T("Szenario-#"))) te.stage++; break;
    case 2: if (TE_Click(TS_T("Spieler-Eigenschaften-# ..."))) te.stage++; break;
    case 3: if (TE_Find(TS_T("Spieler-Name-#")) && TE_Click(TS_T("Computer-#"))) te.stage++; break;
    case 4: if (TE_Click(TS_T("Nichts-#"))) te.stage++; break; /* the popup's last entry */
    case 5: if (!TS_Player(ed_sc.work.w3i, 2) && TE_Click(TS_T("OK-#"))) te.stage++; break;
    case 6:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(ed.doc.count == 1 && ARRAY_COUNT(ed.doc.w3i->playerList) == 2 && (s = TS_ScriptText()));
        if (s) {
            T_ASSERT(strstr(s, "call SetPlayers( 2 )") && !strstr(s, "call DefineStartLocation( 2,"));
            T_ASSERT(!strstr(s, "SetPlayerController( Player(2)") && !strstr(s, "SetPlayerTeam( Player(2)"));
            T_ASSERT(strstr(s, "call SetPlayerTechMaxAllowed( Player(1), 'hfoo', 0 )"));
            T_ASSERT(!strstr(s, "InitTechTree_Player2"));
            T_ASSERT(strstr(s, TS_T("DNCLordaeronTerrain-#.mdl")) && strstr(s, TS_T("\"LordaeronSummerDay-#\"")));
            T_ASSERT(strstr(s, "call BJassAssert(GetPlayerTechMaxAllowed(Player(2), 'hfoo') == 0")); /* not WE's */
        }
        /* the status bar names the parts the OK rewrote, under World Editor's own notice */
        T_ASSERT(strstr(ed.status, TS_T("Eigener Skript-Code-#")) != NULL);
        T_ASSERT(strstr(ed.status, "(war3map.j: config, InitCustomPlayerSlots, InitCustomTeams, TechTree") != NULL);
        if (TE_Click("endfunction")) te.stage++; /* the caret into the window's text */
        break;
    case 7: TE_Key(SDLK_END, 0), te.stage++; break;
    case 8: TE_Type(" //x"), te.stage++; break;
    case 9:
        if (ed.doc.count != 2) break;
        T_ASSERT(Ed_UndoCmd()->kind == CMD_SCRIPT && (s = TS_ScriptText()));
        T_ASSERT(s && strstr(s, " //x") && strstr(s, "call SetPlayers( 2 )")); /* the typing, and the rewrite stays */
        Ed_Undo(), Ed_Undo();
        T_ASSERT(TS_Kept());
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
    free(s);
}

TEST(editor, scenario_ok_rewrites_world_editor_script_parts) {
    FOR_LOOP(e, 2) {
        TE_Begin(TS_StepScript);
        Cvar_Set("fs_expansion", ts_editions[e].expansion);
        ts_ed = e;
        TE_Run(TS_SCENARIO);
        T_EQ(te.stage, 10u);
    }
    free(ts_script), ts_script = NULL;
    Cvar_Set("fs_expansion", "0");
}

/* w3_scenario.c on its own: a player added in number order with a name of the word and its number (in war3map.wts),
 * in the first force when no force holds it; removed with its start locations and out of every force mask but an all
 * players one (~0); a force added, its name the word and its count, removed only when empty. */
TEST(editor, scenario_players_and_forces_stay_consistent) {
    w3iPlayer_t players[2] = { { .number = 0, .type = 1 }, { .number = 3, .type = 1 } };
    w3iForce_t forces[2] = { { .players = 0x1 }, { .players = 0x8 } };
    w3iFile_t w = { .format = 25, .camera = { -512, -512, 512, 512 } };
    dooUnit_t starts[1] = { { .id = W3_START_LOCATION, .player = 3, .pos = { 64, 64 } } };
    unitsFile_t units = { 0 };
    w.playerList = malloc(sizeof(players)), w.forces = malloc(sizeof(forces)), units.units = malloc(sizeof(starts));
    T_ASSERT(w.playerList && w.forces && units.units);
    if (!w.playerList || !w.forces || !units.units) return;
    memcpy(w.playerList, players, sizeof(players)), ARRAY_COUNT(w.playerList) = 2;
    memcpy(w.forces, forces, sizeof(forces)), ARRAY_COUNT(w.forces) = 2;
    memcpy(units.units, starts, sizeof(starts)), ARRAY_COUNT(units.units) = 1;
    FOR_EACH_ARRAY(w3iPlayer_t, p, w.playerList) p->name = strdup("");
    FOR_EACH_ARRAY(w3iForce_t, f, w.forces) f->name = strdup("");
    w3NewPlayer_t const add = { 2, 2, 3, "Spieler", NULL };
    T_ASSERT(W3_AddPlayer(&w, NULL, &units, &add));
    T_ASSERT(ARRAY_COUNT(w.playerList) == 3 && w.playerList[1].number == 2 && w.playerList[1].type == 2);
    T_STREQ(w.playerList[1].name, "Spieler 3");
    T_ASSERT(w.playerList[1].start[0] == 0 && w.playerList[1].start[1] == 0); /* no start location: the centre */
    T_ASSERT(w.forces[0].players == 0x5 && w.forces[1].players == 0x8);
    T_ASSERT(!W3_AddPlayer(&w, NULL, &units, &add)); /* the map's already */
    T_ASSERT(W3_RemovePlayer(&w, &units, 3));
    T_ASSERT(ARRAY_COUNT(w.playerList) == 2 && ARRAY_COUNT(units.units) == 0 && w.forces[1].players == 0);
    w.forces[1].players = ~0u;
    T_ASSERT(W3_RemovePlayer(&w, &units, 0) && w.forces[0].players == 0x4 && w.forces[1].players == ~0u);
    T_ASSERT(W3_AddForce(&w, NULL, "Streitmacht") && ARRAY_COUNT(w.forces) == 3);
    T_STREQ(w.forces[2].name, "Streitmacht 3");
    T_ASSERT(!W3_RemoveForce(&w, 0) && W3_RemoveForce(&w, 2) && ARRAY_COUNT(w.forces) == 2);
    W3_SetForce(&w, 2, 1);
    T_ASSERT(w.forces[0].players == 0 && w.forces[1].players == ~0u);
    FOR_EACH_ARRAY(w3iPlayer_t, p, w.playerList) free(p->name);
    FOR_EACH_ARRAY(w3iForce_t, f, w.forces) free(f->name);
    free(w.playerList), free(w.forces), free(units.units);
}

/* w3_jassgen.c on its own: a script in World Editor's form is left byte for byte when war3map.w3i says what it says
 * (its line ends kept), a new section goes before the Players section and its call into main before InitBlizzard, a
 * part not in World Editor's form leaves the whole script as it is. */
TEST(editor, scenario_script_rewrite_keeps_world_editor_form) {
#define TS_RULE "//***************************************************************************\r\n"
#define TS_SECTION(title) TS_RULE "//*\r\n//*  " title "\r\n//*\r\n" TS_RULE "\r\n"
    /* the parts World Editor writes into every script: the globals, here of a map with nothing placed, which has no Unit
     * Creation section */
    static char const head[] = TS_SECTION("Global Variables") "globals\r\n    // Generated\r\nendglobals\r\n\r\n"
                               "function InitGlobals takes nothing returns nothing\r\nendfunction\r\n\r\n"
                               TS_SECTION("Triggers")
                               "function InitCustomTriggers takes nothing returns nothing\r\nendfunction\r\n\r\n"
                               TS_SECTION("Players");
    static char const tail[] = "function InitCustomPlayerSlots takes nothing returns nothing\r\nendfunction\r\n\r\n"
                               "function InitCustomTeams takes nothing returns nothing\r\nendfunction\r\n\r\n"
                               "function main takes nothing returns nothing\r\n"
                               "    call SetCameraBounds( 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 )\r\n"
                               "    call InitBlizzard(  )\r\nendfunction\r\n\r\n"
                               "function config takes nothing returns nothing\r\nendfunction\r\n";
    w3iPlayer_t player = { .number = 0, .type = 1, .race = 1, .flags = 1, .name = (char *)"" };
    w3iTech_t tech = { 0x1, MAKEFOURCC('h', 'f', 'o', 'o') };
    w3iFile_t w = { .format = 18, .flags = use_custom_techtree, .hasTech = true };
    w3eFile_t e = { .width = 33, .height = 33, .center = { -2048, -2048 } };
    w.playerList = &player, ARRAY_COUNT(w.playerList) = 1;
    w.techs = &tech, ARRAY_COUNT(w.techs) = 1;
    w3JassIn_t const in = { .w3i = &w, .w3e = &e, .ability = TS_NoAbility };
    char script[2048];
    snprintf(script, sizeof(script), "%s%s", head, tail);
    w3Text_t first = { 0 }, again = { 0 };
    w3JassResult_t r = W3_JassRewrite(&in, script, (uint32_t)strlen(script), &first);
    T_ASSERT(!r.foreign && r.changed && first.text);
    if (!first.text) return;
    char const *section = strstr(first.text, "//*  TechTree\r\n"), *players = strstr(first.text, "//*  Players\r\n");
    char const *call = strstr(first.text, "    call InitTechTree(  )\r\n    call InitBlizzard(  )\r\n");
    T_ASSERT(section && players && section < players && call);
    T_ASSERT(strstr(first.text, "    call SetPlayerTechMaxAllowed( Player(0), 'hfoo', 0 )\r\n") != NULL);
    T_ASSERT(!strstr(first.text, "\n\n")); /* the script's line ends */
    r = W3_JassRewrite(&in, first.text, first.len, &again);
    T_ASSERT(!r.foreign && !r.changed && again.len == first.len && !memcmp(again.text, first.text, first.len));
    W3_TextFree(&again);
    ARRAY_COUNT(w.techs) = 0, w.flags = 0;
    r = W3_JassRewrite(&in, first.text, first.len, &again); /* the section goes, and main's call with it */
    T_ASSERT(!r.foreign && again.text && !strstr(again.text, "TechTree") && !strstr(again.text, "InitTechTree"));
    W3_TextFree(&again);
    char *foreign = strdup(first.text);
    char *at = foreign ? strstr(foreign, "    call SetPlayerTechMaxAllowed") : NULL;
    if (at) memcpy(at, "\tcall", 5); /* a tab where World Editor indents with spaces */
    r = W3_JassRewrite(&in, foreign, (uint32_t)strlen(foreign ? foreign : ""), &again);
    T_ASSERT(at && r.foreign && !r.changed && again.len == strlen(foreign) && !memcmp(again.text, foreign, again.len));
    W3_TextFree(&again), W3_TextFree(&first), free(foreign);
}
