#ifdef BZ_TESTS
/*
 * t_profile_name_quotes.c — a profile Name written as one quoted string.
 *
 * DotA v6.78c writes Name in quotes in its profile files (774 of them in Units\CampaignUnitStrings.txt: [n076]
 * Name="Single player commands enabled. You may use commands like", [Harf] Name="Omniknight"). 1.29.2 shows the
 * name without the quotes, both in GetObjectName text (the map's single-player message) and as a unit's name. We showed
 * the quotes. The fixture's [nquo] has a comma inside its quotes, which stays part of the name.
 */
#include "test.h"
#include "../g_local.h"

void setup_test_world(void);

#define ID_QUOTED MAKEFOURCC('n','q','u','o')

TEST(wc3_profile_name_quotes, a_quoted_name_reads_without_its_quotes) {
    setup_test_world();
    T_STREQ(G_ObjectName(ID_QUOTED), "Test Quoted, Unit");
    T_STREQ(G_UnitName(ID_QUOTED), "Test Quoted, Unit");
}
#endif
