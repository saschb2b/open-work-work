/*
 * test_launcher_highlight_column.c - the column beside a highlight's text in What's New (client/cl_launcher_news.c):
 * the installed release's picture, or the next stories of a release that is not installed. It narrows for a longer text
 * and goes only when the narrowest still cuts the text. With its font's own spacing (#2958) the 0.19.1 text ran two
 * lines longer and lost its picture, as any text a line too long for the widest column did.
 */

#include "test_launcher.h"

/* Characters of the first highlight's text. In the stand-in's measure the text's height at 1280x720 holds 9 lines of
 * it: 586 characters beside the widest column for the next stories, 627 beside the narrowest, 1026 without one. */
enum { HC_SHORT = 500, HC_LONGER = 605, HC_WHOLE = 900 };

static cstring_t hc_want; /* whether the column shows: "UP NEXT" or nothing */
static char hc_title[32]; /* each check's own release title: the one before shows until the updater's thread answers */

static void hc_step(void) {
    if (!LT_Find(hc_title)) return;
    T_ASSERT(LT_DrawnPart("word word"));
    T_ASSERT(!LT_DrawnPart("word..."));
    T_EQ(LT_Find("UP NEXT") != NULL, hc_want != NULL);
    lt.stage = 1;
    Cmd_ExecuteString("launcher_quit");
}

/* Whether the reader shows the next stories beside a first highlight of `chars` characters. */
static void hc_check(uint32_t chars, cstring_t want) {
    PATHSTR dir;
    char path[MAX_PATHLEN + 16];
    LT_Begin(hc_step);
    hc_want = want;
    snprintf(path, sizeof(path), "%s/update.json", lt.feed);
    FILE *f = fopen(path, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    snprintf(hc_title, sizeof(hc_title), "Two stories, %u", chars);
    fprintf(f, "{\"tag\":\"v1.2.3\",\"title\":\"%s\",\"entries\":[\"First\",\"Second\"],\"details\":[\"", hc_title);
    for (uint32_t i = 0; i + 5 <= chars; i += 5) fputs(i ? " word" : "word", f);
    fputs("\",\"Short.\"]}", f);
    fclose(f);
    LT_Install("launcher-column", true, dir);
    Cvar_Set("data", dir);
    Cmd_ExecuteString("update_check");
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 1u);
    LT_Feed("v0.2.0", "One file to start");
}

TEST(launcher, the_column_beside_a_highlight_narrows_before_it_goes) {
    hc_check(HC_SHORT, "UP NEXT");
    hc_check(HC_LONGER, "UP NEXT");
    hc_check(HC_WHOLE, NULL);
}
