/*
 * t_parse_segment_tail.c - parse_segment (jlex.c) hands out one static buffer per token, and ability-list readers take
 * the first four bytes of a token as a rawcode without checking its length (memcpy(&code, token, 4)). The buffer was
 * cleared whole before every token, most of parse_segment's share of DotA 6.83c's game frame (#1268); it is now
 * cleared only where the last token wrote. These pin what readers saw: the bytes after a token are zero, after a longer token, an empty
 * one and the end of the list.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "../../jass/jlex.h"

/* The first four bytes of the next token as a rawcode, the way the ability-list readers copy them. */
static uint32_t pst_code(wordExtractor_t *parser) {
    cstring_t const token = parse_segment(parser);
    uint32_t code = 0;
    if (token) memcpy(&code, token, sizeof(code));
    return token ? code : UINT32_MAX;
}

TEST(parse_segment_tail, bytes_after_a_token_stay_zero) {
    wordExtractor_t parser = { .buffer = "Abcdefgh,Ab,,\"Q\",X", .delimiters = "" };
    cstring_t last = NULL;
    T_EQ(pst_code(&parser), MAKEFOURCC('A', 'b', 'c', 'd'));
    T_EQ(pst_code(&parser), MAKEFOURCC('A', 'b', 0, 0));
    T_EQ(pst_code(&parser), 0u);
    T_EQ(pst_code(&parser), MAKEFOURCC('Q', 0, 0, 0));
    T_EQ(pst_code(&parser), MAKEFOURCC('X', 0, 0, 0));
    T_EQ(pst_code(&parser), UINT32_MAX);
    /* A list's last token read again after the end is empty, as the whole-buffer clear left it. */
    wordExtractor_t again = { .buffer = "Hpal", .delimiters = "" };
    last = parse_segment(&again);
    T_ASSERT(parse_segment(&again) == NULL);
    T_STREQ(last, "");
}
#endif
