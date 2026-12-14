#ifdef BZ_TESTS
/* A custom campaign's object data (war3campaign.w3u in the .w3n the map is stored in) lies under the map's own:
 * the campaign's records first, the map's merged on top, the campaign's TRIGSTR_ texts read from war3campaign.wts
 * and the map's left for war3map.wts (#575). */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "common/mpq.h"

void reset_entities(void);
void setup_test_world(void);

static handle_t campobj_container;
static __typeof__(gi.AccessAsset) campobj_access;

/* The engine's answer for the map's container (sv_game.c PF_AccessAsset) is the test's archive; other reads go on. */
static bool campobj_access_asset(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    if (mode != GAME_ASSET_CONTAINER) return campobj_access(path, mode, io);
    io->bytes = campobj_container;
    return campobj_container != NULL;
}

static void campobj_u32(uint8_t **p, uint32_t v) { memcpy(*p, &v, 4); *p += 4; }
static void campobj_str(uint8_t **p, cstring_t s) { size_t n = strlen(s) + 1; memcpy(*p, s, n); *p += n; }

/* One war3map.w3u-format file (version 2) holding changed standard units, each with one modification. */
typedef struct {
    uint32_t unit, field, type;
    cstring_t text;
    uint32_t value;
} campObjMod_t;

static uint32_t campobj_w3u(uint8_t *buf, campObjMod_t const *mods, uint32_t count) {
    uint8_t *p = buf;
    campobj_u32(&p, 2), campobj_u32(&p, count);
    FOR_LOOP(i, count) {
        campobj_u32(&p, mods[i].unit), campobj_u32(&p, 0), campobj_u32(&p, 1);
        campobj_u32(&p, mods[i].field), campobj_u32(&p, mods[i].type);
        if (mods[i].type == mod_string) campobj_str(&p, mods[i].text);
        else campobj_u32(&p, mods[i].value);
        campobj_u32(&p, 0);
    }
    campobj_u32(&p, 0); /* no custom units */
    return (uint32_t)(p - buf);
}

static handle_t campobj_archive(cstring_t name) {
    handle_t archive = NULL;
    T_ASSERT(SFileCreateArchive(Test_TempPath(name), 0, 16, &archive));
    return archive;
}

/* Written files are readable once the archive is closed and opened again. */
static handle_t campobj_reopen(handle_t archive, cstring_t name) {
    handle_t opened = NULL;
    T_ASSERT(SFileCloseArchive(archive));
    T_ASSERT(SFileOpenArchive(Test_TempPath(name), 0, 0, &opened));
    return opened;
}

static void campobj_free_units(void) {
    unitData_t **lists[2] = { &world.info.originalUnits, &world.info.userCreatedUnits };
    uint32_t *counts[2] = { &world.info.num_originalUnits, &world.info.num_userCreatedUnits };
    FOR_LOOP(k, 2) {
        FOR_LOOP(i, *counts[k]) {
            FOR_LOOP(j, (*lists[k])[i].numbeOfModifications) gi.MemFree((*lists[k])[i].modifications[j].data);
            gi.MemFree((*lists[k])[i].modifications);
        }
        gi.MemFree(*lists[k]), *lists[k] = NULL, *counts[k] = 0;
    }
}

TEST(wc3_campaign_objects, a_campaign_map_plays_with_the_campaigns_units_under_its_own) {
    uint32_t const hfoo = MAKEFOURCC('h', 'f', 'o', 'o'), hkni = MAKEFOURCC('h', 'k', 'n', 'i');
    uint32_t const hpea = MAKEFOURCC('h', 'p', 'e', 'a');
    uint32_t const unam = MAKEFOURCC('u', 'n', 'a', 'm'), uhpm = MAKEFOURCC('u', 'h', 'p', 'm');
    campObjMod_t const campaign[] = {
        { hfoo, unam, mod_string, "TRIGSTR_001" },
        { hfoo, uhpm, mod_int, NULL, 111 },
        { hkni, uhpm, mod_int, NULL, 333 },
    };
    campObjMod_t const map[] = {
        { hfoo, uhpm, mod_int, NULL, 222 },
        { hpea, unam, mod_string, "TRIGSTR_001" },
    };
    char const wts[] = "STRING 1\r\n{\r\nCampaign Footman\r\n}\r\n";
    uint8_t buf[512];
    uint32_t size;
    handle_t archive;

    reset_entities();
    setup_test_world();
    if (!(campobj_container = campobj_archive("campaign-objects.w3n"))) return;
    size = campobj_w3u(buf, campaign, sizeof(campaign) / sizeof(*campaign));
    T_ASSERT(SFileAddFileFromBuffer(campobj_container, "war3campaign.w3u", buf, size));
    T_ASSERT(SFileAddFileFromBuffer(campobj_container, "war3campaign.wts", wts, sizeof(wts) - 1));
    if (!(archive = campobj_archive("campaign-objects-map.w3x"))) return SFileCloseArchive(campobj_container), (void)0;
    size = campobj_w3u(buf, map, sizeof(map) / sizeof(*map));
    T_ASSERT(SFileAddFileFromBuffer(archive, "war3map.w3u", buf, size));
    campobj_container = campobj_reopen(campobj_container, "campaign-objects.w3n");
    archive = campobj_reopen(archive, "campaign-objects-map.w3x");
    if (!campobj_container || !archive) return;

    campobj_access = gi.AccessAsset, gi.AccessAsset = campobj_access_asset;
    CM_ReadUnits(archive);
    gi.AccessAsset = campobj_access;
    SFileCloseArchive(archive);
    SFileCloseArchive(campobj_container);

    T_EQ(world.info.num_originalUnits, 4u); /* the campaign's two hfoo records (one per change) and hkni, the map's hpea */
    G_SetMapUnitOverrides(&world.info);
    T_STREQ(G_UnitProfile(hfoo)->name, "Campaign Footman");
    T_FEQ(G_UnitBalance(hfoo)->baseHealth, 222.0f, 0.01f); /* the map's value over the campaign's */
    T_FEQ(G_UnitBalance(hkni)->baseHealth, 333.0f, 0.01f);
    T_STREQ(G_UnitProfile(hpea)->name, "TRIGSTR_001"); /* the map's own string waits for war3map.wts */
    G_SetMapUnitOverrides(NULL);
    campobj_free_units();
}

TEST(wc3_campaign_objects, a_map_outside_a_campaign_reads_only_its_own) {
    uint32_t const hfoo = MAKEFOURCC('h', 'f', 'o', 'o'), uhpm = MAKEFOURCC('u', 'h', 'p', 'm');
    campObjMod_t const map[] = { { hfoo, uhpm, mod_int, NULL, 222 } };
    uint8_t buf[128];
    uint32_t size;
    handle_t archive;

    reset_entities();
    setup_test_world();
    if (!(archive = campobj_archive("campaign-objects-alone.w3x"))) return;
    size = campobj_w3u(buf, map, 1);
    T_ASSERT(SFileAddFileFromBuffer(archive, "war3map.w3u", buf, size));
    if (!(archive = campobj_reopen(archive, "campaign-objects-alone.w3x"))) return;
    campobj_container = NULL;
    campobj_access = gi.AccessAsset, gi.AccessAsset = campobj_access_asset;
    CM_ReadUnits(archive);
    gi.AccessAsset = campobj_access;
    SFileCloseArchive(archive);
    T_EQ(world.info.num_originalUnits, 1u);
    if (world.info.num_originalUnits == 1u) T_EQ(world.info.originalUnits[0].numbeOfModifications, 1u);
    campobj_free_units();
}
#endif
