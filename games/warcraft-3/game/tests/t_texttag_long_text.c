#ifdef BZ_TESTS
/*
 * t_texttag_long_text.c - a text tag keeps the whole text the script gave it. Troll And Elves 9.0 VN shows the
 * chosen map's description (about 150 bytes) as a text tag; 1.29.2 drew it whole, ours kept 95 bytes and stopped at
 * "The bases are on the". Probe texttag-length.j (2026-12-14): 1.29.2 drew texts of 1100, 2000 and 4000 bytes in
 * full (docs/games/warcraft-3/multiboard-and-texttag.md#size-and-storage).
 */
#include "test.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

/* The map's literal spans lines, as World Editor writes one. */
#define TLT_DUSTERS "\nThe Dusters\n\nSize: Small\nDifficulty: Normal\nSpecial characteristics: The bases are on " \
                    "the lower level, it weakened slightly vision of Survivors."

/* The text of the last TE_TEXT_TAG the game wrote. */
static char tlt_sent[2048];

static void tlt_write(pfWriteType_t type, void const *value) {
    if (type == PF_STRING) strlcpy(tlt_sent, value, sizeof(tlt_sent));
}
static void tlt_multicast(vec3_t const *origin, multicast_t to) { (void)origin; (void)to; }
static int tlt_font(cstring_t name, uint32_t size) { (void)name; (void)size; return 1; }

TEST(wc3_texttag_long_text, a_tag_keeps_and_sends_its_whole_text) {
    void (*saved_write)(pfWriteType_t, void const *) = gi.Write;
    void (*saved_multicast)(vec3_t const *, multicast_t) = gi.multicast;
    int (*saved_font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    texttag_t const *dusters = &level.texttags[0], *longest = &level.texttags[1];
    setup_test_world();
    gi.Write = tlt_write, gi.multicast = tlt_multicast, game_test_media.FontIndex = tlt_font;
    T_ASSERT(run_test_jass(
        "globals\n  string s = \"1015:\"\nendglobals\n"
        "function main takes nothing returns nothing\n"
        "  local texttag t = CreateTextTag()\n"
        "  local texttag u = CreateTextTag()\n"
        "  call SetTextTagPos(t, 0.0, 0.0, 0.0)\n"
        "  call SetTextTagText(t, \"" TLT_DUSTERS "\", 0.023)\n"
        "  loop\n"
        "    exitwhen StringLength(s) >= 1013\n"
        "    set s = s + \"|r\"\n"
        "  endloop\n"
        "  call SetTextTagPos(u, 0.0, 0.0, 0.0)\n"
        "  call SetTextTagText(u, s + \"OK\", 0.023)\n"
        "endfunction\n"));
    T_ASSERT(dusters->inuse && longest->inuse);
    T_STREQ(dusters->text, TLT_DUSTERS);
    T_EQ(strlen(longest->text), 1015u);
    T_STREQ(longest->text + 1013, "OK");
    T_STREQ(tlt_sent, longest->text); /* the client is sent all of it */
    gi.Write = saved_write, gi.multicast = saved_multicast, game_test_media.FontIndex = saved_font;
}
#endif
