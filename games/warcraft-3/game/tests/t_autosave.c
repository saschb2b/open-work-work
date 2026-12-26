#ifdef BZ_TESTS
/*
 * t_autosave.c - a solo game saves itself (session/g_autosave.c, #2968, docs/games/warcraft-3/automatic-saves.md):
 * when, when not, what it keeps, who hears of it, and how the F10 menu's lists show it. A save folder of names stands
 * in for the engine's, newest first as FS_ListSaves gives it.
 */
#include "t_utils.h"
#include "common/save_names.h"
#include "../session/g_autosave.h"

#define ASV_ROOM 24 // names; the stand-in save folder's size, more than any test puts there
#define ASV_MINUTE 60000 // game ms
#define ASV_QUIET 3000 // game ms of play without a cinematic, a dialog or a pause before an automatic save

static struct {
    char names[ASV_ROOM][CMDARG_LEN];
    uint32_t count;
    uint32_t asked;         /* saves the game asked for */
    char last[CMDARG_LEN];  /* the name of the last one */
    char said[128];         /* the last text sent to the player */
    cstring_t minutes;      /* sv_autosave */
    PATHSTR file;           /* the one real save that every name stands for */
    bool full, remote;      /* the disk takes no save; the player sits at another machine */
} asv;

static mapInfo_t asv_info;
static struct {
    __typeof__(gi.RequestSession) session;
    __typeof__(gi.VisitCatalog) catalog;
    __typeof__(gi.EditStorage) edit;
    __typeof__(gi.StoragePath) storage;
    __typeof__(gi.CvarString) cvar;
    __typeof__(gi.ClientIsLocal) local;
    __typeof__(gi.Write) write;
    mapInfo_t const *info;
} asv_old;

static void asv_remove(cstring_t name) {
    FOR_LOOP(i, asv.count) if (!strcmp(asv.names[i], name)) {
        memmove(asv.names + i, asv.names + i + 1, (asv.count - i - 1) * sizeof(*asv.names));
        asv.count--;
        return;
    }
}

/* A save written now is the newest one, on top of the folder; one of the same name is replaced. */
static void asv_put(cstring_t name) {
    asv_remove(name);
    memmove(asv.names + 1, asv.names, asv.count * sizeof(*asv.names));
    snprintf(asv.names[0], sizeof(asv.names[0]), "%s", name);
    asv.count++;
}

static bool asv_has(cstring_t name) {
    FOR_LOOP(i, asv.count) if (!strcmp(asv.names[i], name)) return true;
    return false;
}

/* The server's part of a named save (SV_SaveNamed). */
static void asv_session(sessionAction_t action, cstring_t name) {
    T_EQ(action, SESSION_SAVE_NAMED);
    asv.asked++;
    snprintf(asv.last, sizeof(asv.last), "%s", name);
    if (!G_Checkpoint(GAME_CHECKPOINT_BEFORE_SAVE, name) || asv.full) return;
    asv_put(name);
    G_Checkpoint(GAME_CHECKPOINT_SAVE_COMMITTED, name);
}

/* As the engine does, it reads all names before the first visit, which may take a save away. */
static uint32_t asv_catalog(gameCatalogKind_t kind, cstring_t dir, gameCatalogVisit_t visit, void *context) {
    char names[ASV_ROOM][CMDARG_LEN];
    uint32_t const count = asv.count;
    (void)dir;
    if (kind != GAME_CATALOG_SAVES) return 0;
    memcpy(names, asv.names, sizeof(names));
    FOR_LOOP(i, count) visit(names[i], context);
    return count;
}

static bool asv_edit(gameStorageKind_t kind, gameStorageEdit_t edit, cstring_t name, cstring_t destination) {
    T_ASSERT(kind == GAME_STORAGE_SAVE && edit == GAME_STORAGE_REMOVE && !destination);
    asv_remove(name);
    return true;
}

static bool asv_storage(gameStorageKind_t kind, gameStorageAccess_t access, cstring_t name, string_t out, uint32_t size) {
    (void)kind, (void)access, (void)name;
    snprintf(out, size, "%s", asv.file);
    return true;
}

static cstring_t asv_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "sv_autosave") ? asv.minutes : asv_old.cvar(name, fallback);
}

static bool asv_local(edict_t *ent) { return ent && ent->client == game.clients && !asv.remote; }

static void asv_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type == PF_UIFRAME && frame->text && *frame->text) snprintf(asv.said, sizeof(asv.said), "%s", frame->text);
}

/* One person at this machine against a computer, on Maps\Test\Autosave.w3x, saving every `minutes`. */
static void asv_begin(cstring_t minutes) {
    setup_test_world();
    memset(&asv, 0, sizeof(asv)), memset(&asv_info, 0, sizeof(asv_info));
    memset(&level.autosave, 0, sizeof(level.autosave));
    asv.minutes = minutes;
    asv_old.info = level.mapinfo;
    FOR_LOOP(i, 2) asv_info.players[i].used = true;
    asv_info.players[0].playerType = kPlayerTypeHuman, asv_info.players[1].playerType = kPlayerTypeComputer;
    level.mapinfo = &asv_info;
    snprintf(level.map_path, sizeof(level.map_path), "Maps\\Test\\Autosave.w3x");
    level.time = 10 * ASV_MINUTE, level.framenum = level.time / FRAMETIME;
    game.clients[0].mapplayer = asv_info.players;
    game.clients[0].connected = true;
    game.clients[0].ps.client_ui_state = CLIENT_UI_GAME;
    asv_old.session = gi.RequestSession, gi.RequestSession = asv_session;
    asv_old.catalog = gi.VisitCatalog, gi.VisitCatalog = asv_catalog;
    asv_old.edit = gi.EditStorage, gi.EditStorage = asv_edit;
    asv_old.storage = gi.StoragePath, gi.StoragePath = asv_storage;
    asv_old.cvar = gi.CvarString, gi.CvarString = asv_cvar;
    asv_old.local = gi.ClientIsLocal, gi.ClientIsLocal = asv_local;
    asv_old.write = gi.Write, gi.Write = asv_write;
}

static void asv_end(void) {
    gi.RequestSession = asv_old.session, gi.VisitCatalog = asv_old.catalog, gi.EditStorage = asv_old.edit;
    gi.StoragePath = asv_old.storage, gi.CvarString = asv_old.cvar, gi.ClientIsLocal = asv_old.local;
    gi.Write = asv_old.write;
    level.mapinfo = asv_old.info;
    level.setup.campaign_session = false;
    memset(&level.autosave, 0, sizeof(level.autosave));
    game.clients[0].mapplayer = NULL, game.clients[0].connected = false;
}

/* The end of every frame for `msec` of play. */
static void asv_play(uint32_t msec) {
    for (uint32_t t = 0; t < msec; t += FRAMETIME) {
        level.time += FRAMETIME, level.framenum++;
        G_RunAutosave();
    }
}

TEST(wc3_autosave, a_solo_game_saves_itself_after_the_minutes_of_play) {
    asv_begin("5");
    asv_play(5 * ASV_MINUTE);
    T_EQ(asv.asked, 0u);
    asv_play(FRAMETIME);
    T_EQ(asv.asked, 1u);
    T_ASSERT(!strncmp(asv.last, "~Autosave_", 10));
    T_ASSERT(WC3_SaveIsAutomatic(asv.last));
    asv_play(5 * ASV_MINUTE - FRAMETIME);
    T_EQ(asv.asked, 1u);
    asv_play(FRAMETIME);
    T_EQ(asv.asked, 2u);
    asv.minutes = "0";
    asv_play(30 * ASV_MINUTE);
    T_EQ(asv.asked, 2u);
    asv_end();
}

/* The whole frame reaches it, after everything the frame has to do. */
TEST(wc3_autosave, the_games_frame_runs_it) {
    asv_begin("1");
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, ASV_MINUTE / FRAMETIME) level.time += FRAMETIME, globals.RunFrame();
    T_EQ(asv.asked, 0u);
    level.time += FRAMETIME, globals.RunFrame();
    T_EQ(asv.asked, 1u);
    asv_end();
}

/* Due but in a cinematic, a dialog or a pause, the save waits until the player has played on for a moment. */
TEST(wc3_autosave, it_waits_for_a_quiet_moment) {
    bool *const flags[] = { &level.script_paused, &level.quest_paused, &level.modal_paused, &game.clients[0].no_control };
    asv_begin("5");
    asv_play(4 * ASV_MINUTE);
    FOR_LOOP(i, sizeof(flags) / sizeof(*flags)) {
        uint32_t const before = asv.asked;
        *flags[i] = true;
        asv_play(7 * ASV_MINUTE);
        T_EQ(asv.asked, before);
        *flags[i] = false;
        asv_play(ASV_QUIET - FRAMETIME);
        T_EQ(asv.asked, before);
        asv_play(FRAMETIME);
        T_EQ(asv.asked, before + 1);
    }
    game.clients[0].ps.client_ui_state = CLIENT_UI_CINEMATIC;
    asv_play(7 * ASV_MINUTE);
    T_EQ(asv.asked, 4u);
    game.clients[0].ps.client_ui_state = CLIENT_UI_GAME;
    asv_play(ASV_QUIET);
    T_EQ(asv.asked, 5u);
    asv_end();
}

/* A mission's first save comes with its first quiet moment, after the opening scene. One that a save continues has none
 * of its own then, and neither has a map outside the campaign. */
TEST(wc3_autosave, a_mission_is_saved_as_it_begins) {
    asv_begin("15");
    level.time = level.framenum = 0;
    level.setup.campaign_session = true;
    game.clients[0].ps.client_ui_state = CLIENT_UI_CINEMATIC;
    asv_play(2 * ASV_MINUTE);
    T_EQ(asv.asked, 0u);
    game.clients[0].ps.client_ui_state = CLIENT_UI_GAME;
    asv_play(ASV_QUIET);
    T_EQ(asv.asked, 1u);
    asv_play(15 * ASV_MINUTE - FRAMETIME);
    T_EQ(asv.asked, 1u);
    asv_play(FRAMETIME);
    T_EQ(asv.asked, 2u);

    memset(&level.autosave, 0, sizeof(level.autosave)); /* the map's start before a load; its time and frame are saved */
    asv_play(ASV_QUIET + FRAMETIME);
    T_EQ(asv.asked, 2u);

    memset(&level.autosave, 0, sizeof(level.autosave));
    level.time = level.framenum = 0;
    level.setup.campaign_session = false;
    asv_play(ASV_QUIET + FRAMETIME);
    T_EQ(asv.asked, 2u);
    asv_end();
}

TEST(wc3_autosave, switched_off_a_mission_is_not_saved_either) {
    asv_begin("0");
    level.time = level.framenum = 0;
    level.setup.campaign_session = true;
    asv_play(ASV_MINUTE);
    T_EQ(asv.asked, 0u);
    asv.minutes = "5"; /* switched on in the mission: its next quiet moment is the beginning that is left */
    asv_play(FRAMETIME);
    T_EQ(asv.asked, 1u);
    asv_end();
}

/* Nobody asked for the save, so nothing is said about it. A player's own save is announced as before. */
TEST(wc3_autosave, it_goes_by_without_a_word) {
    asv_begin("5");
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    asv_play(5 * ASV_MINUTE + FRAMETIME);
    T_EQ(asv.asked, 1u);
    T_STREQ(asv.said, "");
    T_ASSERT(!G_AutosaveRuns());
    gi.RequestSession(SESSION_SAVE_NAMED, "mine");
    T_STREQ(asv.said, "Game saved.");
    asv_end();
}

/* The bonus campaign puts its other zones under the player's name when the player saves. A save of ours would set that
 * off, so a map that listens is left alone. */
TEST(wc3_autosave, a_map_that_listens_to_saves_has_none) {
    asv_begin("5");
    T_ASSERT(run_test_jass(
        "globals\n"
        " integer asv_saves = 0\n"
        "endglobals\n"
        "function asv_saved takes nothing returns nothing\n"
        " set asv_saves = asv_saves + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        " local trigger t = CreateTrigger()\n"
        " call TriggerRegisterGameEvent(t, EVENT_GAME_SAVE)\n"
        " call TriggerAddAction(t, function asv_saved)\n"
        "endfunction\n"));
    asv_play(6 * ASV_MINUTE);
    T_EQ(asv.asked, 0u);
    asv_end();
}

/* Three automatic saves are kept, and nothing a player made is ever taken for one, whatever it is called. */
TEST(wc3_autosave, the_oldest_automatic_save_goes_and_the_players_own_stay) {
    static cstring_t const own[] = {
        "quick", "Human02_2026-01-01_10-00-00", "~Human02", "~2026-01-01_10-00-0x", "Automatic: Human02_2026-01-01_10-00-00",
    };
    asv_begin("5");
    asv_put("~Human01_2026-01-01_09-00-00");
    asv_put(own[0]), asv_put(own[1]);
    asv_put("~Human01_2026-01-01_09-05-00");
    asv_put(own[2]), asv_put(own[3]);
    asv_put("~Human02_2026-01-01_10-00-00");
    asv_put(own[4]);
    asv_play(5 * ASV_MINUTE + FRAMETIME);
    T_EQ(asv.asked, 1u);
    T_ASSERT(asv_has(asv.last));
    T_ASSERT(asv_has("~Human02_2026-01-01_10-00-00"));
    T_ASSERT(asv_has("~Human01_2026-01-01_09-05-00"));
    T_ASSERT(!asv_has("~Human01_2026-01-01_09-00-00"));
    FOR_LOOP(i, sizeof(own) / sizeof(*own)) T_ASSERT(asv_has(own[i]));
    asv_end();
}

/* A full disk: the player is told, and the older saves stay as they are. */
TEST(wc3_autosave, a_failed_save_is_said_and_takes_none_away) {
    asv_begin("5");
    FOR_LOOP(i, 4) asv_put((cstring_t[]){ "~2026-01-01_09-00-00", "~2026-01-01_09-05-00", "~2026-01-01_09-10-00", "~2026-01-01_09-15-00" }[i]);
    asv.full = true;
    asv_play(5 * ASV_MINUTE + FRAMETIME);
    T_EQ(asv.asked, 1u);
    T_STREQ(asv.said, "The automatic save could not be written.");
    T_EQ(asv.count, 4u);
    asv_play(4 * ASV_MINUTE);
    T_EQ(asv.asked, 1u); /* not again every frame */
    asv_end();
}

/* Only a game that one person plays at this machine saves itself. */
TEST(wc3_autosave, nobody_to_save_for) {
    asv_begin("5");
    asv_info.players[1].playerType = kPlayerTypeHuman; /* a LAN game */
    asv_play(6 * ASV_MINUTE);
    T_EQ(asv.asked, 0u);
    asv_info.players[1].playerType = kPlayerTypeComputer;
    asv.remote = true; /* a dedicated server */
    asv_play(6 * ASV_MINUTE);
    T_EQ(asv.asked, 0u);
    asv.remote = false;
    game.clients[0].jass.removed = true; /* the player has won or lost */
    asv_play(6 * ASV_MINUTE);
    T_EQ(asv.asked, 0u);
    game.clients[0].jass.removed = false;
    asv_play(ASV_QUIET);
    T_EQ(asv.asked, 1u);
    asv_end();
}

/* A name typed with the mark loses it, so a player's save cannot become one that is replaced. */
TEST(wc3_autosave, a_typed_name_loses_the_mark) {
    asv_begin("0");
    G_ClientCommand(&g_edicts[0], 2, (cstring_t[]){ "menu_save_named", " ~~Human02_2026-01-01_10-00-00" });
    T_STREQ(asv.last, "Human02_2026-01-01_10-00-00");
    G_ClientCommand(&g_edicts[0], 2, (cstring_t[]){ "menu_save_named", "~" });
    T_EQ(asv.asked, 1u);
    asv_end();
}

/* The save panel's controls stand in as one placeholder, as in t_mp_save.c. */
static void asv_open_panel(cstring_t command) {
    static frameDef_t part;
    memset(&part, 0, sizeof(part));
    UI_ResetHud();
    hud.menu.EscMenuMainPanel = UI_Spawn(FT_FRAME, NULL);
    hud.menu.EscMenuBackdrop = UI_Spawn(FT_FRAME, hud.menu.EscMenuMainPanel);
    hud.save_menu.EscMenuSaveGamePanel = hud.save_menu.EscMenuSaveLoadContainer = &part;
    hud.save_list_art.MapListBox = hud.save_list_art.MapListBoxBackdrop = hud.save_list_art.MapListScrollBar = &part;
    hud.save_menu.SaveOnly = hud.save_menu.LoadOnly = hud.save_menu.SaveGameFileEditBox = &part;
    hud.save_menu.SaveGameFileEditBoxText = UI_Spawn(FT_TEXT, hud.menu.EscMenuBackdrop);
    hud.save_menu.SaveGameSaveButton = hud.save_menu.SaveGameCancelButton = &part;
    hud.save_menu.SaveGameDeleteButton = UI_Spawn(FT_GLUETEXTBUTTON, hud.menu.EscMenuBackdrop);
    hud.save_menu.LoadGameLoadButton = &part;
    hud.save_menu.LoadGameCancelButton = UI_Spawn(FT_GLUETEXTBUTTON, hud.menu.EscMenuBackdrop);
    UI_InitFrame(&hud.save_list, FT_LISTBOX);
    UI_SetParent(&hud.save_list, hud.save_list_art.MapListBox);
    G_ClientCommand(&g_edicts[0], 1, (cstring_t[]){ command });
}

/* Load begins with the automatic saves, named as such, and opens on the newest save of all. Save leaves them out: a
 * click there takes the row's name for the save to write. */
TEST(wc3_autosave, the_load_list_shows_them_apart_and_opens_on_the_newest) {
    EscMenuMainPanelGame_t const old_menu = hud.menu;
    EscMenuSaveGamePanel_t const old_save_menu = hud.save_menu;
    asv_begin("5");
    snprintf(asv.file, sizeof(asv.file), "%s", Test_TempPath("asv-list.sav"));
    T_ASSERT(WriteGame(asv.file));
    asv_put("~Human01_2026-01-01_09-00-00");
    asv_put("quick");
    asv_put("~Human02_2026-01-01_10-00-00");
    asv_put("mine");
    asv_open_panel("menu_load_game");
    T_STREQ(hud.save_list.Text,
            "Automatic: Human02_2026-01-01_10-00-00\t~Human02_2026-01-01_10-00-00\n"
            "Automatic: Human01_2026-01-01_09-00-00\t~Human01_2026-01-01_09-00-00\n"
            "mine\tmine\n"
            "Quick Save\tquick");
    T_EQ(hud.save_list.ListBox.Selected, 2u);
    asv_put("~Human02_2026-01-01_10-05-00");
    asv_open_panel("menu_load_game");
    T_EQ(hud.save_list.ListBox.Selected, 0u);
    asv_open_panel("menu_save_game");
    T_STREQ(hud.save_list.Text, "mine\tmine\nQuick Save\tquick");
    remove(asv.file);
    hud.menu = old_menu, hud.save_menu = old_save_menu;
    asv_end();
}

/* Twenty saves are more than the 1024 bytes UI_SetText takes: the list ended in the middle of a name. */
TEST(wc3_autosave, a_long_list_is_whole) {
    EscMenuMainPanelGame_t const old_menu = hud.menu;
    EscMenuSaveGamePanel_t const old_save_menu = hud.save_menu;
    char name[CMDARG_LEN];
    asv_begin("5");
    snprintf(asv.file, sizeof(asv.file), "%s", Test_TempPath("asv-long.sav"));
    T_ASSERT(WriteGame(asv.file));
    FOR_LOOP(i, 20) snprintf(name, sizeof(name), "NightElf04_2026-01-01_%02u-00-00", (unsigned)i), asv_put(name);
    asv_open_panel("menu_load_game");
    T_ASSERT(strlen(hud.save_list.Text) > 1024);
    cstring_t const last = strrchr(hud.save_list.Text, '\n');
    T_NOT_NULL(last);
    T_STREQ(last ? last + 1 : "", "NightElf04_2026-01-01_00-00-00\tNightElf04_2026-01-01_00-00-00");
    remove(asv.file);
    hud.menu = old_menu, hud.save_menu = old_save_menu;
    asv_end();
}

/* A save of another version cannot be loaded, and the main menu's list says so. Any other file it leaves out as before. */
TEST(wc3_autosave, a_save_of_another_version_is_told_from_no_save) {
    PATHSTR path, map;
    uint32_t version = 0;
    FILE *f;
    setup_test_world();
    snprintf(path, sizeof(path), "%s", Test_TempPath("asv-foreign.sav"));
    T_ASSERT(WriteGame(path));
    T_ASSERT(G_GetSaveMap(path, map, sizeof(map)));
    T_ASSERT(!G_SaveIsForeign(path));

    T_NOT_NULL(f = fopen(path, "r+b"));
    if (!f) return;
    fseek(f, sizeof(version), SEEK_SET);
    T_EQ(fread(&version, sizeof(version), 1, f), 1u);
    version--;
    fseek(f, sizeof(version), SEEK_SET);
    T_EQ(fwrite(&version, sizeof(version), 1, f), 1u);
    fclose(f);
    T_ASSERT(!G_GetSaveMap(path, map, sizeof(map)));
    T_ASSERT(G_SaveIsForeign(path));

    T_NOT_NULL(f = fopen(path, "wb"));
    if (!f) return;
    fputs("not a save at all", f);
    fclose(f);
    T_ASSERT(!G_SaveIsForeign(path));
    remove(path);
    T_ASSERT(!G_SaveIsForeign(path));
}
#endif
