/* Exercise the published note format through the local updater and the real launcher's input loop. */
#include "test_launcher.h"

static void reader_step(void) {
    if (!LT_Find("On your way")) return;
    switch (lt.stage) {
    case 0:
        T_ASSERT(LT_Find("Find your favourite map."));
        T_ASSERT(LT_Find("Saves still load."));
        T_ASSERT(LT_Find("Try a shortcut or use File."));
        T_ASSERT(LT_Click("Next"));
        break;
    case 1:
        T_ASSERT(LT_Find("Ready to go."));
        T_ASSERT(!LT_Find("Try a shortcut or use File."));
        T_ASSERT(LT_Click("3 more changes"));
        break;
    case 2:
        T_ASSERT(LT_Find("Music resumes."));
        T_ASSERT(LT_Click("Fixes"));
        break;
    case 3:
        T_ASSERT(LT_Find("Saves work."));
        T_ASSERT(!LT_Find("Music resumes."));
        LT_Pad(SDL_CONTROLLER_BUTTON_B);
        break;
    case 4:
        T_ASSERT(LT_Find("Ready to go."));
        T_ASSERT(LT_Click("Previous"));
        LT_Move(600, 400); /* leave Previous so its tooltip doesn't duplicate the Up Next label */
        break;
    case 5:
        T_ASSERT(LT_Find("Try a shortcut or use File."));
        T_ASSERT(LT_Find("UP NEXT"));
        T_ASSERT(LT_Click("Start playing"));
        break;
    case 6:
        T_ASSERT(LT_Find("Ready to go."));
        T_ASSERT(!lt.url[0]);
        T_EQ(lt.starts, 0u);
        Cmd_ExecuteString("launcher_quit");
        break;
    }
    lt.stage++;
}

TEST(launcher, release_reader_browses_highlights_and_topics_locally) {
    PATHSTR dir;
    char path[MAX_PATHLEN + 16];
    LT_Begin(reader_step);
    snprintf(path, sizeof(path), "%s/update.json", lt.feed);
    FILE *f = fopen(path, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    fputs("{\"tag\":\"v1.2.3\",\"title\":\"On your way\",\"entries\":[\"Open a map\",\"Start playing\"],"
          "\"intro\":\"Find your favourite map.\",\"notice\":\"Saves still load.\",\"pictures\":3,"
          "\"details\":[\"Try a shortcut or use File.\",\"Ready to go.\"],"
          "\"sections\":[{\"title\":\"Sounds\",\"entries\":[\"Music resumes.\",\"Music stops.\"]},"
          "{\"title\":\"Fixes\",\"entries\":[\"Saves work.\"]}]}", f);
    fclose(f);
    LT_Install("launcher-reader", true, dir);
    Cvar_Set("data", dir);
    Cmd_ExecuteString("update_check");
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 7u);
    LT_Feed("v0.2.0", "One file to start");
}

/* A refresh can replace a long topic while the user is on its last page. Verify the focus, page and highlight
 * all belong to the new snapshot, and that update.json cannot claim the installed copy's pictures. */
static void reader_refresh(void) {
    static updNews_t notes;
    uint32_t id = 0;
    switch (lt.stage) {
    case 0: {
        updateStatus_t st;
        if (!LT_Find("New edition")) return;
        CL_UpdateStatus(&st);
        T_ASSERT(!st.looking);
        T_ASSERT(CL_UpdateNews(&notes, &id));
        T_ASSERT(!CL_UpdateNews(&notes, &id));
        T_EQ(notes.pictures, 0u);
        T_ASSERT(LT_Click("25 more changes"));
        break;
    }
    case 1:
        T_ASSERT(LT_Find("Row 1") && !LT_Find("Row 25"));
        LT_Key(SDLK_PAGEUP);
        break;
    case 2:
        T_ASSERT(!LT_Find("Row 1") && LT_Find("Row 25"));
        /* sdl2-compat loses a pushed wheel's integer delta. Deliver both events in order, as LT_Drop does. */
        CL_LauncherEvent(&(SDL_Event){ .motion = { .type = SDL_MOUSEMOTION, .x = 600, .y = 400 } });
        CL_LauncherEvent(&(SDL_Event){ .wheel = { .type = SDL_MOUSEWHEEL, .y = -1 } });
        break;
    case 3:
        T_ASSERT(LT_Find("Row 1") && !LT_Find("Row 25"));
        /* More input queued before the next layout must not step through the old pager and land on Play. */
        LT_Pad(SDL_CONTROLLER_BUTTON_B);
        LT_Key(SDLK_UP);
        LT_Key(SDLK_LEFT);
        LT_Key(SDLK_LEFT);
        LT_Key(SDLK_RETURN);
        break;
    case 4:
        T_EQ(lt.starts, 0u);
        T_ASSERT(!lt.url[0]);
        T_ASSERT(LT_Click("25 more changes"));
        break;
    case 5:
        LT_Key(SDLK_PAGEUP);
        break;
    case 6:
        T_ASSERT(LT_Find("Row 25"));
        LT_Feed("v1.2.5", "Next edition");
        LT_Key(SDLK_F5);
        break;
    case 7:
        if (!LT_Find("Next edition")) return;
        T_ASSERT(!LT_Find("Row 1") && !LT_Find("Back to highlights"));
        T_ASSERT(LT_Find("First entry") && LT_Find("Second entry"));
        T_ASSERT(LT_Click("Buy me a coffee"));
        break;
    case 8:
        T_STREQ(lt.url, "https://buymeacoffee.com/saschb2b");
        LT_Feed("v1.2.6", "Final edition");
        LT_Key(SDLK_F5);
        break;
    case 9:
        if (!LT_Find("Final edition")) return;
        /* Refresh must not move focus off the footer link. Left from there always reaches Release Notes. */
        LT_Key(SDLK_LEFT);
        LT_Key(SDLK_RETURN);
        break;
    case 10:
        T_ASSERT(strstr(lt.url, "/releases/tag/v1.2.6"));
        T_EQ(lt.starts, 0u);
        Cmd_ExecuteString("launcher_quit");
        break;
    }
    lt.stage++;
}

TEST(launcher, release_reader_pages_and_refreshes) {
    PATHSTR dir;
    char path[MAX_PATHLEN + 16];
    LT_Begin(reader_refresh);
    snprintf(path, sizeof(path), "%s/update.json", lt.feed);
    FILE *f = fopen(path, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    fputs("{\"tag\":\"v1.2.4\",\"title\":\"New edition\",\"entries\":[\"See it\"],\"pictures\":1,"
          "\"details\":[\"The first feature.\"],\"sections\":[{\"title\":\"New\",\"entries\":[", f);
    for (int i = 1; i <= 25; i++) fprintf(f, "%s\"Row %d\"", i > 1 ? "," : "", i);
    fputs("]}]}", f);
    fclose(f);
    LT_Install("launcher-refresh", true, dir);
    Cvar_Set("data", dir);
    Cmd_ExecuteString("update_check");
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 11u);
    LT_Feed("v0.2.0", "One file to start");
}

TEST(launcher, release_reader_pairs_and_validates_paragraphs) {
    static updNews_t notes;
    char const json[] = "{\"tag\":\"v1.0.0\",\"entries\":[\"\",\"Last\"],\"details\":[\"Skip\",\"Caf\\u00e9.\"],"
                        "\"pictures\":2,\"sections\":[{\"title\":\"Empty\",\"entries\":[]},"
                        "{\"title\":\"New\",\"entries\":[\"\",\"Shown.\"]}]}";
    cstring_t const invalid[] = {
        "\"intro\":42", "\"details\":[false]", "\"details\":[\"orphan\"]", "\"sections\":true",
        "\"sections\":[{}]", "\"sections\":[{\"title\":\"Invalid\",\"entries\":[1]}]",
        "\"sections\":[{\"title\":\"Invalid\",\"entries\":[\"row\",]}]",
    };
    T_ASSERT(UPD_ParseNews(json, strlen(json), &notes));
    T_EQ(notes.num_entries, 1u);
    T_STREQ(notes.details[0], "Caf\xc3\xa9.");
    T_EQ(notes.num_topics, 1u);
    T_EQ(notes.num_rows, 1u);
    T_STREQ(notes.rows[0], "Shown.");
    T_EQ(notes.pictures, 2u);
    FOR_LOOP(i, sizeof(invalid) / sizeof(*invalid)) {
        char bad[160];
        snprintf(bad, sizeof(bad), "{\"tag\":\"v1.0.0\",%s}", invalid[i]);
        T_ASSERT(!UPD_ParseNews(bad, strlen(bad), &notes));
    }
}
