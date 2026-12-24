#ifdef BZ_TESTS
/* A war3map.wts string spans every line between "{" and "}", and 1.29.2 draws its line breaks: Sheep Tag 8.0's credits
 * (STRING 115, CRLF lines) show as eight lines in retail. The reader appended the lines with nothing between them, so
 * we drew "SHEEP TAG mod by Mat [MD]Special thanks to makers of 1.2LESpecial thanks ..." as one paragraph, and it
 * skipped blank lines, which joined a map's paragraphs. The text keeps the file's own line breaks; the font draws
 * "\r\n", "\n" and "\r" each as one break (docs/text-line-breaks.md). */
#include "test.h"
#include "../g_local.h"
#include "common/cmodel.h"

static cstring_t tsl_text(mapInfo_t const *info, int32_t id) {
    for (mapTrigStr_t const *s = info->strings; s; s = s->next) if (s->id == id) return s->text;
    return NULL;
}

TEST(wc3_trigstr_lines, a_string_keeps_its_line_breaks_and_blank_lines) {
    static char const wts[] =
        "STRING 115\r\n{\r\nSHEEP TAG mod by Mat [MD]\r\nSpecial thanks to makers of 1.2LE\r\n}\r\n\r\n"
        "STRING 2\r\n{\r\nFirst paragraph.\r\n\r\nSecond paragraph.\r\n}\r\n\r\n"
        "STRING 3\n{\nFootman\n}\n\n"
        "STRING 4\n// a comment line World Editor writes\n{\n}\n";
    static mapInfo_t info;

    memset(&info, 0, sizeof(info));
    CM_ParseStrings(wts, &info);
    T_STREQ(tsl_text(&info, 115), "SHEEP TAG mod by Mat [MD]\r\nSpecial thanks to makers of 1.2LE");
    T_STREQ(tsl_text(&info, 2), "First paragraph.\r\n\r\nSecond paragraph.");
    T_STREQ(tsl_text(&info, 3), "Footman");
    T_STREQ(tsl_text(&info, 4), "");
    CM_FreeMapInfo(&info);
}

/* Localized Blizzard maps carry UTF-8's byte order mark encoded once more through a Windows code page. The first entry,
 * the map's own name in 39 of the 80 German ones, went unread behind it and showed as TRIGSTR_001. */
TEST(wc3_trigstr_lines, the_first_string_is_read_behind_a_mangled_mark) {
    static cstring_t const marks[] = { "", "\xEF\xBB\xBF", "\xC3\xAF\xC2\xBB\xC2\xBF", "\xC4\x8F\xC2\xBB\xC5\xBC" };
    static mapInfo_t info;
    char wts[128];

    FOR_LOOP(i, sizeof(marks) / sizeof(*marks)) {
        snprintf(wts, sizeof(wts), "%sSTRING 1\r\n{\r\nWiesenwogen\r\n}\r\n\r\nSTRING 2\r\n{\r\n\xC3\x84hren\r\n}\r\n", marks[i]);
        memset(&info, 0, sizeof(info));
        CM_ParseStrings(wts, &info);
        T_ASSERT(tsl_text(&info, 1) && !strcmp(tsl_text(&info, 1), "Wiesenwogen"));
        T_STREQ(tsl_text(&info, 2), "\xC3\x84hren"); /* a text's own letters stay */
        CM_FreeMapInfo(&info);
    }
}

#endif
