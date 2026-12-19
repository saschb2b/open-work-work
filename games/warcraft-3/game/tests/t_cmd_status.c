#ifdef BZ_TESTS
/* The `status` cheat and `god all`: what tools/wc3_campaign_complete.py reads and sets while it plays a campaign
 * mission headless. STATUS carries the map, time, player, cinematic mode, control, pause, result, score screen and
 * whether the player observes;
 * one DIALOG line per button of each script dialog the issuer sees gives the ids `jassdialog` takes.
 * See docs/games/warcraft-3/campaign-completion.md. */
#include "shared/test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);

static char st_text[4096];
static bool st_cheats;

static void st_write(pfWriteType_t type, void const *value) {
    if (type != PF_STRING || !value) return;
    if (st_text[0]) strlcat(st_text, "\n", sizeof(st_text));
    strlcat(st_text, (cstring_t)value, sizeof(st_text));
}
static void st_unicast(edict_t *ent) { (void)ent; }
static cstring_t st_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "sv_cheats") ? (st_cheats ? "1" : "0") : fallback;
}

/* Runs one command as player 0 and keeps only what it printed to the issuer's console. */
static void st_command(uint32_t argc, cstring_t argv[]) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    cstring_t (*old_cvar)(cstring_t, cstring_t) = gi.CvarString;
    bool const old_connected = game.clients[0].connected;
    st_text[0] = '\0';
    gi.Write = st_write, gi.unicast = st_unicast, gi.CvarString = st_cvar;
    game.clients[0].connected = true;
    G_ClientCommand(&g_edicts[0], argc, argv);
    game.clients[0].connected = old_connected;
    gi.Write = old_write, gi.unicast = old_unicast, gi.CvarString = old_cvar;
}

TEST(wc3_cmd_status, reports_cinematic_control_dialog_buttons_and_result) {
    cstring_t status[] = { "status" }, win[] = { "win" };
    jassDialog_t const *dialog = NULL;
    char line[256];

    T_ASSERT(run_test_jass(
        "globals\n"
        "    dialog d = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "    set d = DialogCreate()\n"
        "    call DialogSetMessage(d, \"Victory!\")\n"
        "    call DialogAddButton(d, \"Continue\", 0)\n"
        "    call DialogAddButton(d, \"Quit Mission\", 0)\n"
        "    call DialogDisplay(Player(0), d, true)\n"
        "    call ShowInterface(false, 0)\n"
        "    call EnableUserControl(false)\n"
        "endfunction\n"));
    st_cheats = false;
    st_command(1, status);
    T_ASSERT(strstr(st_text, "cheats are disabled") != NULL);
    T_ASSERT(strstr(st_text, "STATUS") == NULL);

    st_cheats = true;
    st_command(1, status);
    T_ASSERT(strstr(st_text, "STATUS map=") == st_text);
    T_ASSERT(strstr(st_text, " player=0 ui=cinematic control=0 ") != NULL);
    T_ASSERT(strstr(st_text, " result=-1 score=0") != NULL);
    T_ASSERT(strstr(st_text, level.setup.campaign_session ? " campaign=1 " : " campaign=0 ") != NULL); /* --coop-campaign */
    T_ASSERT(strstr(st_text, " observer=0\n") != NULL); /* lan_pair.py --on-defeat reads who watches */
    FOR_LOOP(i, level.dialog_count) if (level.dialogs[i].inuse) dialog = &level.dialogs[i];
    T_NOT_NULL(dialog);
    FOR_LOOP(b, level.dialog_button_count) {
        jassDialogButton_t const *button = &level.dialog_buttons[b];
        if (!button->inuse || button->dialog_id != dialog->id) continue;
        snprintf(line, sizeof(line), "\nDIALOG %u %u %s", (unsigned)dialog->id, (unsigned)button->id, button->text);
        T_ASSERT(strstr(st_text, line) != NULL);
    }
    T_ASSERT(strstr(st_text, " Continue") != NULL && strstr(st_text, " Quit Mission") != NULL);

    st_command(1, win);
    st_command(1, status);
    T_ASSERT(strstr(st_text, " result=0 ") != NULL); /* PLAYER_GAME_RESULT_VICTORY */
}

static char st_session[MAX_PATHLEN];
static void st_request_session(sessionAction_t action, cstring_t arg) { (void)action; strlcpy(st_session, arg, sizeof(st_session)); }
void G_TestResetScoreTransition(void);
void G_TestPresentScoreTransition(void);

/* The single-player score screen after a victory takes only its own commands (G_ClientCommand); status must still
 * answer, or a driver waiting on it never learns that the score screen wants Continue. */
TEST(wc3_cmd_status, answers_on_the_terminal_score_screen_and_reports_it) {
    void (*old_session)(sessionAction_t, cstring_t) = gi.RequestSession;
    __typeof__(gi.ResolveMap) old_resolver = gi.ResolveMap;
    cstring_t status[] = { "status" }, cont[] = { "scorescreen_continue" };

    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    G_ResetScriptSave();
    gi.RequestSession = st_request_session, gi.ResolveMap = NULL, st_session[0] = '\0';
    game.clients[0].connected = true;
    G_RequestChangeLevel("Maps\\Campaign\\Human03.w3m", true);
    G_TestPresentScoreTransition();
    T_ASSERT(G_ScoreTransitionTerminal());
    st_cheats = true;
    st_command(1, status);
    T_ASSERT(strstr(st_text, "STATUS map=") == st_text);
    T_ASSERT(strstr(st_text, " score=1") != NULL);
    st_command(1, cont);
    T_STREQ(st_session, "Maps\\Campaign\\Human03.w3m");
    gi.RequestSession = old_session, gi.ResolveMap = old_resolver;
    G_TestResetScoreTransition();
}

TEST(wc3_cmd_status, roster_line_names_relation_kind_hidden_and_invulnerable) {
    cstring_t roster[] = { "roster", "enemy" };
    edict_t *mine = NULL, *theirs = NULL;
    char line[160];

    setup_test_world(); /* the bare state's map ends at 512, 384, and CreateUnit keeps a unit inside it */
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    local unit u = CreateUnit(Player(1), 'hfoo', 512, -64, 0)\n"
        "    call CreateUnit(Player(0), 'hfoo', 0, 0, 0)\n"
        "    call ShowUnit(u, false)\n"
        "    call SetUnitInvulnerable(u, true)\n"
        "endfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->unit_state && ent->class_id == MAKEFOURCC('h', 'f', 'o', 'o')) {
        if (ent->s.player == 0) mine = ent;
        else theirs = ent;
    }
    T_NOT_NULL(mine);
    T_NOT_NULL(theirs);
    T_ASSERT(G_RosterLine(line, sizeof(line), 0, mine));
    T_ASSERT(strstr(line, " hfoo player=0 rel=own kind=unit x=0 y=0 hidden=0 inv=0") != NULL);
    T_ASSERT(G_RosterLine(line, sizeof(line), 0, theirs));
    T_ASSERT(strstr(line, " hfoo player=1 rel=enemy kind=unit x=512 y=-64 hidden=1 inv=1") != NULL);
    T_ASSERT(!G_RosterLine(line, sizeof(line), 0, &g_edicts[0])); /* the player edict is no unit */
    st_cheats = true;
    st_command(2, roster);
    T_ASSERT(strstr(st_text, "ROSTER_END 1") != NULL);
}

/* What a chapter hands to the next (Rexxar's stash) is checked through the carried items: slot order, empty slots
 * skipped, no items= at all for an empty inventory. */
TEST(wc3_cmd_status, roster_line_lists_carried_items) {
    edict_t *hero = NULL;
    char line[200];

    setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    local unit h = CreateUnit(Player(0), 'Hpal', 128, 128, 0)\n"
        "    call UnitAddItemToSlotById(h, 'spro', 0)\n"
        "    call UnitAddItemToSlotById(h, 'ratf', 2)\n"
        "    call CreateUnit(Player(0), 'Hpal', 256, 128, 0)\n"
        "endfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->unit_state && ent->class_id == MAKEFOURCC('H', 'p', 'a', 'l')) {
        T_ASSERT(G_RosterLine(line, sizeof(line), 0, ent));
        if (ent->s.origin2.x < 200.0f) {
            hero = ent;
            T_ASSERT(strstr(line, " items=spro,ratf") != NULL);
        } else {
            T_ASSERT(strstr(line, " items=") == NULL);
        }
    }
    T_NOT_NULL(hero);
}

/* A prison opens when its gate dies, so a driver must find gates: `roster destructable CODE...` lists the living
 * destructables of those rawcodes, and no unit filter lists any destructable. */
TEST(wc3_cmd_status, roster_lists_destructables_by_rawcode_only) {
    static cstring_t const slk = /* the fixture MPQ has no DestructableData row the test can rely on */
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"ID\"\n"
        "C;Y1;X2;K\"file\"\n"
        "C;Y1;X3;K\"targType\"\n"
        "C;Y1;X4;K\"HP\"\n"
        "C;Y2;X1;K\"B004\"\n"
        "C;Y2;X2;K\"Doodads\\Test\\Test\"\n"
        "C;Y2;X3;K\"debris\"\n"
        "C;Y2;X4;K100\n"
        "E\n";
    cstring_t gates[] = { "roster", "destructable", "B004" }, other[] = { "roster", "destructable", "LTlt" };
    cstring_t neutral[] = { "roster", "neutral" };
    slkTestData_t *rows = parse_slk_string(slk), *saved;
    edict_t *gate = NULL;
    char line[160];

    setup_test_world();
    saved = G_SetSLKRows("DestructableData", rows);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    call CreateDestructable('B004', 128, 256, 0, 1, 0)\n"
        "    call KillDestructable(CreateDestructable('B004', -128, 256, 0, 1, 0))\n"
        "endfunction\n"));
    FILTER_EDICTS(ent, G_IsDestructable(ent) && ent->class_id == MAKEFOURCC('B', '0', '0', '4') && !M_IsDead(ent))
        gate = ent;
    T_NOT_NULL(gate);
    T_ASSERT(G_RosterLine(line, sizeof(line), 0, gate));
    T_ASSERT(strstr(line, " B004 player=") != NULL);
    T_ASSERT(strstr(line, " rel=neutral kind=destructable x=128 y=256 hidden=0 inv=0 life=100") != NULL);
    st_cheats = true;
    st_command(3, gates);
    T_ASSERT(strstr(st_text, "ROSTER_END 1") != NULL); /* the dead one is not listed */
    st_command(3, other);
    T_ASSERT(strstr(st_text, "ROSTER_END 0") != NULL);
    st_command(2, neutral);
    T_ASSERT(strstr(st_text, "ROSTER_END 0") != NULL);
    G_SetSLKRows("DestructableData", saved);
    free_slk_rows(rows);
}

TEST(wc3_cmd_status, fog_off_reveals_for_the_issuer_alone) {
    cstring_t off[] = { "fog", "off" }, on[] = { "fog", "on" }, bad[] = { "fog" };
    uint32_t const other = game.clients[1].ps.rdflags;

    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    st_cheats = true;
    st_command(1, bad);
    T_ASSERT(strstr(st_text, "usage: fog on|off") != NULL);
    st_command(2, off);
    T_ASSERT(game.clients[0].ps.rdflags & RDF_NOFOG);
    T_ASSERT(game.clients[0].ps.rdflags & RDF_NOFOGMASK);
    T_EQ(game.clients[1].ps.rdflags, other);
    st_command(2, on);
    T_ASSERT(!(game.clients[0].ps.rdflags & (RDF_NOFOG | RDF_NOFOGMASK)));
}

TEST(wc3_cmd_status, god_all_sets_every_unit_of_the_issuer_and_no_other) {
    cstring_t on[] = { "god", "all", "on" }, off[] = { "god", "all", "off" }, bad[] = { "god", "all" };
    edict_t *mine = NULL, *theirs = NULL;

    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    call CreateUnit(Player(0), 'hfoo', 0, 0, 0)\n"
        "    call CreateUnit(Player(0), 'hfoo', 128, 0, 0)\n"
        "    call CreateUnit(Player(1), 'hfoo', 512, 0, 0)\n"
        "endfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->unit_state && ent->class_id == MAKEFOURCC('h', 'f', 'o', 'o')) {
        if (ent->s.player == 0) mine = ent;
        else theirs = ent;
    }
    T_NOT_NULL(mine);
    T_NOT_NULL(theirs);
    st_cheats = true;
    st_command(2, bad);
    T_ASSERT(strstr(st_text, "usage: god all on|off") != NULL);
    st_command(3, on);
    T_ASSERT(strstr(st_text, "god on for 2 units of player 0") != NULL);
    T_ASSERT(G_UnitHasFlag(mine, UNIT_FLAG_INVULNERABLE));
    T_ASSERT(!G_UnitHasFlag(theirs, UNIT_FLAG_INVULNERABLE));
    st_command(3, off);
    T_ASSERT(!G_UnitHasFlag(mine, UNIT_FLAG_INVULNERABLE));
}
#endif
