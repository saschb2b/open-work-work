/* #1222. GetDestructableName returns the destructable type's Name: a WESTRING_ key resolves through
 * WorldEditStrings without its quotes, a map's own name is kept as written, and no name or no destructable gives
 * an empty string. It was unimplemented, which stopped the calling trigger (retail: "Summer Tree Wall"). */
#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);

TEST(wc3_destructable_name, resolves_world_edit_strings_and_keeps_map_names) {
    static cstring_t const slk =
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"ID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"targType\"\nC;Y1;X4;K\"HP\"\nC;Y1;X5;K\"Name\"\n"
        "C;Y2;X1;K\"B0N1\"\nC;Y2;X2;K\"Doodads\\Test\\Test\"\nC;Y2;X3;K\"debris\"\nC;Y2;X4;K100\n"
        "C;Y2;X5;K\"WESTRING_DEST_ELVEN_GATE_HORIZONTAL\"\n"
        "C;Y3;X1;K\"B0N2\"\nC;Y3;X2;K\"Doodads\\Test\\Test\"\nC;Y3;X3;K\"debris\"\nC;Y3;X4;K100\n"
        "C;Y3;X5;K\"Castle Wall\"\n"
        "C;Y4;X1;K\"B0N3\"\nC;Y4;X2;K\"Doodads\\Test\\Test\"\nC;Y4;X3;K\"debris\"\nC;Y4;X4;K100\n"
        "E\n";
    slkTestData_t *rows = parse_slk_string(slk), *saved;
    setup_test_world();
    saved = G_SetSLKRows("DestructableData", rows);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(GetDestructableName(CreateDestructable('B0N1', 0.0, 0.0, 0.0, 1.0, 0)) == \"Ancient Elven Gate\", \"WESTRING name\")\n"
        "  call BJassAssert(GetDestructableName(CreateDestructable('B0N2', 64.0, 0.0, 0.0, 1.0, 0)) == \"Castle Wall\", \"map name\")\n"
        "  call BJassAssert(GetDestructableName(CreateDestructable('B0N3', 128.0, 0.0, 0.0, 1.0, 0)) == \"\", \"no name\")\n"
        "  call BJassAssert(GetDestructableName(null) == \"\", \"null destructable\")\n"
        "  call BJassAssert(true, \"the trigger kept running after the calls\")\n"
        "endfunction\n"));
    G_SetSLKRows("DestructableData", saved);
    free_slk_rows(rows);
}
#endif
