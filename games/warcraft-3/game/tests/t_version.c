#ifdef BZ_TESTS
/* The JASS version natives answer for the edition being played (docs/games/warcraft-3/custom-map-script-contracts.md).
 * Blizzard.j picks melee starting resources, the random hero roll and the twinked-hero limit from
 * `VersionGet() == VERSION_REIGN_OF_CHAOS`, and common.ai's PickMeleeHero picks three or four heroes per race from
 * `VersionCompatible(VERSION_FROZEN_THRONE)`. The scripts here declare what common.j declares and compare the way
 * those two do; the fixture's own common.j has no version type. */
#include "test.h"
#include "../g_local.h"
#include <stdlib.h>
#include <string.h>

bool run_test_jass(cstring_t src);

/* main() asserts every answer of the three natives for the edition named by `tft` ("true" or "false"). */
#define VERSION_SCRIPT(tft) \
    "type version extends handle\n" \
    "constant native ConvertVersion takes integer i returns version\n" \
    "native VersionGet takes nothing returns version\n" \
    "native VersionCompatible takes version whichVersion returns boolean\n" \
    "native VersionSupported takes version whichVersion returns boolean\n" \
    "globals\n" \
    "  constant version VERSION_REIGN_OF_CHAOS = ConvertVersion(0)\n" \
    "  constant version VERSION_FROZEN_THRONE = ConvertVersion(1)\n" \
    "endglobals\n" \
    "function main takes nothing returns nothing\n" \
    "  local boolean tft = " tft "\n" \
    "  local version v\n" \
    "  set v = VersionGet()\n" \
    "  call BJassAssert((v == VERSION_FROZEN_THRONE) == tft, \"VersionGet equals VERSION_FROZEN_THRONE\")\n" \
    "  call BJassAssert((v == VERSION_REIGN_OF_CHAOS) != tft, \"VersionGet equals VERSION_REIGN_OF_CHAOS\")\n" \
    "  call BJassAssert((v != VERSION_REIGN_OF_CHAOS) == tft, \"VersionGet differs from VERSION_REIGN_OF_CHAOS\")\n" \
    "  call BJassAssert(VERSION_REIGN_OF_CHAOS != VERSION_FROZEN_THRONE, \"the two versions differ\")\n" \
    "  call BJassAssert(VersionCompatible(VERSION_FROZEN_THRONE) == tft, \"compatible with The Frozen Throne\")\n" \
    "  call BJassAssert(VersionCompatible(VERSION_REIGN_OF_CHAOS), \"compatible with Reign of Chaos\")\n" \
    "  call BJassAssert(VersionSupported(VERSION_FROZEN_THRONE) == tft, \"supports The Frozen Throne\")\n" \
    "  call BJassAssert(VersionSupported(VERSION_REIGN_OF_CHAOS), \"supports Reign of Chaos\")\n" \
    "  call BJassAssert(not VersionCompatible(null), \"null is no version\")\n" \
    "endfunction\n"

static cstring_t version_roc_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "fs_expansion") ? "0" : fallback;
}

static cstring_t version_tft_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "fs_expansion") ? "1" : fallback;
}

TEST(wc3_version, frozen_throne_answers_the_expansion) {
    cstring_t (*old)(cstring_t, cstring_t) = gi.CvarString;
    gi.CvarString = version_tft_cvar;
    bool const ok = run_test_jass(VERSION_SCRIPT("true"));
    gi.CvarString = old;
    T_ASSERT(ok);
}

TEST(wc3_version, reign_of_chaos_answers_the_base_game) {
    cstring_t (*old)(cstring_t, cstring_t) = gi.CvarString;
    gi.CvarString = version_roc_cvar;
    bool const ok = run_test_jass(VERSION_SCRIPT("false"));
    gi.CvarString = old;
    T_ASSERT(ok);
}

/* The suite runs once per edition (`-tft` and without): the natives follow the run's own fs_expansion. */
TEST(wc3_version, follows_the_edition_of_the_run) {
    T_ASSERT(run_test_jass(atoi(gi.CvarString("fs_expansion", "0")) ? VERSION_SCRIPT("true") : VERSION_SCRIPT("false")));
}

#endif
