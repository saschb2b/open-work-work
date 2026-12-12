#ifdef BZ_TESTS
/*
 * A war3map.wts entry's text keeps its line breaks. The engine's reader joined the lines of an entry with nothing
 * between them and dropped its blank lines, so Sheep Tag v8.0's credits (STRING 115, one CRLF line per credit, shown
 * with DisplayTextToForce) read "SHEEP TAG mod by Mat [MD]Special thanks to makers of 1.2LE..." on one line. The
 * text now keeps each line end as the file has it (CRLF from World Editor), which the font breaks at, as retail does.
 */
#include "test.h"
#include "../g_local.h"
#include "common/mpq.h"

void CM_ReadStrings(handle_t archive); /* common/world.c; the map loader's step (world_w3.c) */

/* The codec fixture's STRING 10, "First line" and "second line": CRLF in The Frozen Throne's maps, LF in RoC's
 * (tools/wc3fixturegen.py codec_wts). */
TEST(wc3_wts_line_breaks, fixture_string_keeps_its_line_end) {
    static struct { cstring_t map, text; } const cases[] = {
        { "Maps/Codec/TFT.w3x", "First line\r\nsecond line" },
        { "Maps/Codec/RoC.w3m", "First line\nsecond line" },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(cases[0])) {
        mapInfo_t info;
        T_ASSERT(CM_ReadMapInfo(cases[i].map, &info));
        T_STREQ(G_MapString(&info, "TRIGSTR_010"), cases[i].text);
        T_STREQ(G_MapString(&info, "TRIGSTR_011"), "");
        T_STREQ(G_MapString(&info, "TRIGSTR_012"), "Red");
        CM_FreeMapInfo(&info);
    }
}

/* Sheep Tag's credits as its war3map.wts holds them, with a blank line between two paragraphs added: every line
 * break stays, the blank line too, and the next entry is still read on its own. */
TEST(wc3_wts_line_breaks, credits_keep_one_line_per_credit_and_blank_lines) {
    static char const wts[] = "\xEF\xBB\xBFSTRING 115\r\n{\r\nSHEEP TAG mod by Mat [MD]\r\nSpecial thanks to makers of "
                              "1.2LE\r\n\r\nSpecial thanks to TMKF_Patryk\r\n}\r\n\r\nSTRING 116\r\n{\r\nSaving Farm\r\n}\r\n";
    cstring_t path = Test_TempPath("wts-line-breaks.mpq");
    mapInfo_t const saved = world.info;
    handle_t archive;

    T_ASSERT(SFileCreateArchive(path, 0, 16, &archive));
    T_ASSERT(SFileAddFileFromBuffer(archive, "war3map.wts", wts, (uint32_t)(sizeof(wts) - 1)));
    T_ASSERT(SFileCloseArchive(archive));
    T_ASSERT(SFileOpenArchive(path, 0, 0, &archive));
    memset(&world.info, 0, sizeof(world.info));
    CM_ReadStrings(archive);
    SFileCloseArchive(archive);
    T_STREQ(G_MapString(&world.info, "TRIGSTR_115"), "SHEEP TAG mod by Mat [MD]\r\nSpecial thanks to makers of 1.2LE"
                                                     "\r\n\r\nSpecial thanks to TMKF_Patryk");
    T_STREQ(G_MapString(&world.info, "TRIGSTR_116"), "Saving Farm");
    CM_FreeMapInfo(&world.info);
    world.info = saved;
}

#endif
