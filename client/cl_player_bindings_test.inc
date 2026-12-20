/* The player's config.cfg and the shipped key bindings (client/keys.c, Com_ExecConfigs,
 * docs/architecture/runtime.md#player-bindings): a start with the file an earlier version wrote drops that
 * version's retired defaults, so Q reaches the command card again and F12 opens the log (#3244), and the file this
 * version writes holds only what the player changed, so a later default reaches them. Each test runs the real start
 * order over the shipped games/warcraft-3/share/config.cfg and leaves the shipped bindings behind.
 * `python3 tools/oww.py test wc3-engine 'player_bindings.*'` */
#define PBD_FILE "player-bindings.cfg" // the tests' player file, in Test_TempPath

static void pbd_path(char *out, size_t size) { snprintf(out, size, "%s", Test_TempPath(PBD_FILE)); }

/* A start of the program: no binding yet, then the config files with the player's holding `text`, or as the last
 * start left it (NULL). */
static void pbd_start(cstring_t text) {
    char path[MAX_PATHLEN];
    FILE *f;
    pbd_path(path, sizeof(path));
    if (text && (f = fopen(path, "wb"))) fputs(text, f), fclose(f);
    Cmd_ExecuteString("unbindall");
    Cvar_Set("config", path);
    Com_ExecConfigs();
}

/* The player's file as the program's end writes it. */
static cstring_t pbd_write(void) {
    static char text[65536];
    char path[MAX_PATHLEN];
    FILE *f;
    size_t n;
    pbd_path(path, sizeof(path));
    Cvar_WriteConfig(path);
    f = fopen(path, "rb"), n = f ? fread(text, 1, sizeof(text) - 1, f) : 0;
    if (f) fclose(f);
    text[n] = '\0';
    return text;
}

static void pbd_end(void) {
    char path[MAX_PATHLEN];
    pbd_path(path, sizeof(path));
    remove(path);
    pbd_start(NULL);
    Cvar_Set("config", "");
}

/* Versions up to 0.17.1 shipped bind q "cmd quests", up to 0.12 bind F12 "screenshot", and wrote every binding into
 * the player's file. Those lines outlived the defaults: Q opened the Quest Log instead of pressing a card's Q button. */
TEST(player_bindings, an_older_versions_file_loses_the_retired_defaults) {
    pbd_start("bind q \"cmd quests\"\nbind F12 \"screenshot\"\nbind F9 \"cmd quests\"\nbind e \"cmd mine\"\n");
    T_STREQ(Key_GetBinding('q', 0), "");
    T_STREQ(Key_GetBinding(K_F12, 0), "cmd log");
    T_STREQ(Key_GetBinding(K_F9, 0), "cmd quests"); /* still the default */
    T_STREQ(Key_GetBinding('e', 0), "cmd mine");    /* the player's own */
    pbd_end();
}

/* The player's file holds their changes alone: a new binding, a changed default, a default taken off. It used to hold
 * every binding, and a default taken off came back at the next start. */
TEST(player_bindings, the_file_holds_only_the_players_changes) {
    cstring_t text;
    pbd_start("");
    Cmd_ExecuteString("bind e \"cmd mine\"");
    Cmd_ExecuteString("bind F5 \"cmd other\"");
    Cmd_ExecuteString("unbind F6");
    text = pbd_write();
    T_NOT_NULL(strstr(text, "bind e \"cmd mine\"\n"));
    T_NOT_NULL(strstr(text, "bind F5 \"cmd other\"\n"));
    T_NOT_NULL(strstr(text, "unbind F6\n"));
    T_ASSERT(!strstr(text, "cmd quests\"\n") || !strstr(text, "bind F9 "));
    T_ASSERT(!strstr(text, "bind MOUSE1 "));
    pbd_start(NULL);
    T_STREQ(Key_GetBinding('e', 0), "cmd mine");
    T_STREQ(Key_GetBinding(K_F5, 0), "cmd other");
    T_STREQ(Key_GetBinding(K_F6, 0), "");
    T_STREQ(Key_GetBinding(K_F9, 0), "cmd quests");
    pbd_end();
}

/* A player who wants the old key back binds it once and keeps it: only an older version's file is cleaned. */
TEST(player_bindings, a_retired_default_the_player_binds_again_stays) {
    pbd_start("bind q \"cmd quests\"\nbind F12 \"screenshot\"\n");
    Cmd_ExecuteString("bind F12 \"screenshot\"");
    pbd_write();
    pbd_start(NULL);
    T_STREQ(Key_GetBinding(K_F12, 0), "screenshot");
    T_STREQ(Key_GetBinding('q', 0), "");
    pbd_end();
}
