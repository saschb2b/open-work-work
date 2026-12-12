/* test_server_sound_index.c — the server's sound configstring pool. Every unit voice variant takes a slot of its own
 * (UnitAckSounds row and variant), and Legion TD Mega 3.44 meets enough unit types in its first half minute to take
 * all 1023 slots, so the map's own sounds (QuestFailed, ...) were refused and never played. Retail 1.29.2 ships 3330
 * voice and combat variants (UnitAckSounds.slk, UnitCombatSounds.slk): the pool must hold all of them and still take
 * a map's own sounds. */
#include <stdio.h>
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "server/server.h"

#define SSI_STOCK_VARIANTS 3330 // retail 1.29.2 UnitAckSounds + UnitCombatSounds FileNames entries

TEST(server_sound_index, pool_holds_every_stock_voice_variant_and_the_maps_own_sounds) {
    char name[64], alias[32];
    int first = 0, last = 0;

    memset(sv.configstrings[CS_SOUNDS], 0, sizeof(sv.configstrings[0]) * MAX_SOUNDS);
    memset(sv.sound_aliases, 0, sizeof(sv.sound_aliases));
    FOR_LOOP(i, SSI_STOCK_VARIANTS) {
        snprintf(name, sizeof(name), "Units\\Test\\Voice%04u.wav", (unsigned)i);
        snprintf(alias, sizeof(alias), "TestVoice#%u", (unsigned)i);
        last = SV_SoundIndexAlias(name, alias);
        if (!first) first = last;
        if (last <= 0) break;
    }
    T_EQ(first, 1);
    T_EQ(last, SSI_STOCK_VARIANTS);
    T_ASSERT(SV_SoundIndex("Sound\\Interface\\QuestFailed.wav") > SSI_STOCK_VARIANTS);
    T_EQ(SV_SoundIndexAlias("Units\\Test\\Voice0007.wav", "TestVoice#7"), 8); /* a known sound keeps its slot */
    memset(sv.configstrings[CS_SOUNDS], 0, sizeof(sv.configstrings[0]) * MAX_SOUNDS);
    memset(sv.sound_aliases, 0, sizeof(sv.sound_aliases));
}
