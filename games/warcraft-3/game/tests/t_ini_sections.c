#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

/* A repeated section supplies missing keys only. Keys ignore case, section names do not. */
TEST(wc3_sheet_decode, section_lookup_preserves_duplicates_and_reload) {
    stbIniCache_t ini = { 0 };
    T_ASSERT(Stb_IniCacheLoadBuffer(&ini, "[A]\nKey=1\nKEY=2\n[a]\nkey=3\n[A]\nKey=4\nArt=x\n[B]\nKey=5\n"));
    T_STREQ(Stb_IniCacheFind(&ini, "A", "key"), "2");
    T_STREQ(Stb_IniCacheFind(&ini, "a", "Key"), "3");
    T_STREQ(Stb_IniCacheFind(&ini, "A", "art"), "x");
    T_STREQ(Stb_IniCacheFind(&ini, "B", "KEY"), "5");
    T_ASSERT(!Stb_IniCacheFind(&ini, "b", "Key"));
    T_ASSERT(Stb_IniCacheLoadBuffer(&ini, "[A]\nKey=new\n"));
    T_ASSERT(!Stb_IniCacheFind(&ini, "A", "Art"));
    T_STREQ(Stb_IniCacheFind(&ini, "A", "key"), "new");
    Stb_IniCacheFree(&ini);
}
#endif
