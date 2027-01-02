#ifdef BZ_TESTS
/* Reforged 3.0.1 (war3map.w3i format 39, war3mapUnits.doo version 13) parsing and
 * bounded-count OOM safety in CM_ReadInfoInto. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "common/mpq.h"

static void w3i39_put_u32(uint8_t **p, uint32_t v) { memcpy(*p, &v, 4); *p += 4; }
static void w3i39_put_f32(uint8_t **p, float v) { memcpy(*p, &v, 4); *p += 4; }
static void w3i39_put_u8(uint8_t **p, uint8_t v) { *(*p)++ = v; }
static void w3i39_put_str(uint8_t **p, cstring_t s) { size_t n = strlen(s) + 1; memcpy(*p, s, n); *p += n; }

/* A format 39 map of World Editor build `editor`; where its players have their extra word depends on that. */
static size_t w3i39_build_by(uint8_t *buf, uint32_t editor) {
    uint8_t *p = buf;
    w3i39_put_u32(&p, 39); /* fileFormat */
    w3i39_put_u32(&p, 1);  /* numberOfSaves */
    w3i39_put_u32(&p, editor);
    w3i39_put_u32(&p, 3); w3i39_put_u32(&p, 0); w3i39_put_u32(&p, 1); w3i39_put_u32(&p, 24371);
    w3i39_put_str(&p, "DirectStrike");
    w3i39_put_str(&p, "Author");
    w3i39_put_str(&p, "Desc");
    w3i39_put_str(&p, "3v3");
    FOR_LOOP(i, 8) w3i39_put_f32(&p, 0.0f); /* camera bounds */
    FOR_LOOP(i, 4) w3i39_put_u32(&p, 6);    /* margins */
    w3i39_put_u32(&p, 180); w3i39_put_u32(&p, 180);
    w3i39_put_u32(&p, 0x3fe78u);
    w3i39_put_u8(&p, 'Z');
    w3i39_put_u32(&p, 0xffffffffu); /* campaignBackgroundNumber */
    w3i39_put_u32(&p, 64u);         /* format 39 extra field */
    w3i39_put_str(&p, "LoadingScreen.mdx");
    w3i39_put_str(&p, ""); w3i39_put_str(&p, ""); w3i39_put_str(&p, "");
    w3i39_put_u32(&p, 0);           /* gameDataSet */
    w3i39_put_str(&p, ""); w3i39_put_str(&p, ""); w3i39_put_str(&p, ""); w3i39_put_str(&p, "");
    w3i39_put_u32(&p, 0); w3i39_put_f32(&p, 3000.0f); w3i39_put_f32(&p, 7000.0f); w3i39_put_f32(&p, 0.5f);
    w3i39_put_u32(&p, 0xff00001eu); /* fogColor */
    w3i39_put_u32(&p, 0);           /* weatherID */
    FOR_LOOP(i, 6) w3i39_put_u32(&p, 0); /* format 39 secondary fog block (24 bytes) */
    w3i39_put_str(&p, "Dungeon");   /* soundEnvironment */
    w3i39_put_u8(&p, 'Z');          /* lightEnvironmentTileset */
    w3i39_put_u32(&p, 0xff8080ffu); /* waterColor */
    w3i39_put_u32(&p, 0);           /* scriptType */
    w3i39_put_u32(&p, 7);           /* supportedModes */
    w3i39_put_u32(&p, 2);           /* gameDataVersion */
    w3i39_put_u32(&p, 1250); w3i39_put_u32(&p, 1250); w3i39_put_u32(&p, 1250); /* zoom overrides */
    FOR_LOOP(i, 10) w3i39_put_u32(&p, i); /* format 39 extra settings (40 bytes) */
    w3i39_put_u32(&p, 2);           /* num_players */
    FOR_LOOP(i, 2) {
        w3i39_put_u32(&p, i);
        w3i39_put_u32(&p, 1); /* user */
        w3i39_put_u32(&p, 1); /* human */
        w3i39_put_u32(&p, 0x40);
        if (editor >= 7000 && editor < 7003) w3i39_put_u32(&p, 0xffffffffu); /* extra word, ahead of the name */
        w3i39_put_str(&p, i == 0 ? "West" : "East");
        if (editor >= 7003) w3i39_put_u32(&p, 0); /* and after it */
        w3i39_put_f32(&p, i == 0 ? 7104.0f : -7104.0f);
        w3i39_put_f32(&p, 2176.0f);
        w3i39_put_u32(&p, 0); w3i39_put_u32(&p, 4);
        w3i39_put_u32(&p, 0); w3i39_put_u32(&p, 0);
    }
    w3i39_put_u32(&p, 2); /* num_teams */
    w3i39_put_u32(&p, 9); w3i39_put_u32(&p, 0x1u); w3i39_put_str(&p, "Team1");
    w3i39_put_u32(&p, 9); w3i39_put_u32(&p, 0x2u); w3i39_put_str(&p, "Team2");
    w3i39_put_u32(&p, 1); /* num_upgradeAvailabilities */
    w3i39_put_u32(&p, 1); w3i39_put_u32(&p, MAKEFOURCC('R','e','d','c')); w3i39_put_u32(&p, 0); w3i39_put_u32(&p, 2);
    w3i39_put_u32(&p, 0); /* tech */
    w3i39_put_u32(&p, 0); /* randomUnits */
    w3i39_put_u32(&p, 0); /* randomItems */
    return (size_t)(p - buf);
}

static size_t w3i39_build_valid(uint8_t *buf) { return w3i39_build_by(buf, 7003); }

/* Reforged's campaign has format 39 maps of builds 6127 and 7000. Read by 7003's rule their players ran into each other. */
TEST(wc3_w3i_v39, reads_the_players_of_each_editor_build) {
    static uint32_t const builds[] = { 6127, 7000, 7003 };
    FOR_LOOP(i, sizeof(builds) / sizeof(*builds)) {
        cstring_t path = Test_TempPath("w3i-v39-build.mpq");
        handle_t archive = NULL;
        uint8_t buf[1024];
        size_t const len = w3i39_build_by(buf, builds[i]);
        mapInfo_t info = { 0 };
        T_ASSERT(SFileCreateArchive(path, 0, 16, &archive));
        T_ASSERT(SFileAddFileFromBuffer(archive, "war3map.w3i", buf, (uint32_t)len));
        T_ASSERT(SFileCloseArchive(archive));
        T_ASSERT(SFileOpenArchive(path, 0, 0, &archive));
        T_ASSERT(CM_ReadInfoInto(archive, &info, false));
        SFileCloseArchive(archive);
        T_STREQ(info.players[0].playerName, "West");
        T_STREQ(info.players[1].playerName, "East");
        T_ASSERT(fabsf(info.players[1].startingPosition.x + 7104.0f) < 0.01f);
        T_EQ(info.num_teams, 2u);
        CM_FreeMapInfo(&info);
    }
}

/* Version 12 is the campaign's: three integers after the placement ID, the last one counting 36-byte blocks. */
TEST(wc3_w3i_v39, reads_v12_doodads_with_their_extra_blocks) {
    cstring_t path = Test_TempPath("doodads-v12.mpq");
    handle_t archive = NULL;
    uint8_t doo[512];
    uint8_t *p = doo;
    doodad_t *saved_doodads = world.doodads;
    mapInfo_t const saved_info = world.info;
    uint32_t count = 0;

    memset(doo, 0, sizeof(doo));
    memcpy(p, "W3do", 4); p += 4;
    w3i39_put_u32(&p, 12); w3i39_put_u32(&p, 11); w3i39_put_u32(&p, 2);
    FOR_LOOP(i, 2) {
        w3i39_put_u32(&p, MAKEFOURCC('L','T','l','t')); w3i39_put_u32(&p, 0);
        w3i39_put_f32(&p, 64.0f * i); w3i39_put_f32(&p, 0); w3i39_put_f32(&p, 0); w3i39_put_f32(&p, 0);
        FOR_LOOP(k, 3) w3i39_put_f32(&p, 1);
        w3i39_put_u32(&p, MAKEFOURCC('L','T','l','t')); w3i39_put_u32(&p, 0xffffffffu); /* skin, colour */
        w3i39_put_u8(&p, 2); w3i39_put_u8(&p, 100);
        w3i39_put_u32(&p, 0xffffffffu); w3i39_put_u32(&p, 0); /* no drops */
        w3i39_put_u32(&p, 7 + i);
        w3i39_put_u32(&p, 0); w3i39_put_u32(&p, 0); w3i39_put_u32(&p, i == 0);
        if (i == 0) p += 36;
    }
    T_ASSERT(SFileCreateArchive(path, 0, 16, &archive));
    T_ASSERT(SFileAddFileFromBuffer(archive, "war3map.doo", doo, (uint32_t)(p - doo)));
    T_ASSERT(SFileCloseArchive(archive));
    T_ASSERT(SFileOpenArchive(path, 0, 0, &archive));
    world.doodads = NULL;
    memset(&world.info, 0, sizeof(world.info));
    world.info.fileFormat = 39;
    CM_ReadDoodads(archive);
    SFileCloseArchive(archive);
    while (world.doodads) {
        doodad_t *next = world.doodads->next;
        T_EQ(world.doodads->doodID, MAKEFOURCC('L','T','l','t'));
        T_ASSERT(world.doodads->unitID == 7 || world.doodads->unitID == 8);
        count++;
        CM_FreeDoodadPlacementData(world.doodads);
        gi.MemFree(world.doodads);
        world.doodads = next;
    }
    T_EQ(count, 2u);
    world.doodads = saved_doodads;
    world.info = saved_info;
}

TEST(wc3_w3i_v39, reads_format_39_and_rejects_oversized_counts_safely) {
    cstring_t path = Test_TempPath("w3i-v39.mpq");
    cstring_t bad_path = Test_TempPath("w3i-oversized.mpq");
    handle_t archive = NULL;
    uint8_t buf[1024];
    size_t len = w3i39_build_valid(buf);
    mapInfo_t info = { 0 };

    T_ASSERT(SFileCreateArchive(path, 0, 16, &archive));
    T_ASSERT(SFileAddFileFromBuffer(archive, "war3map.w3i", buf, (uint32_t)len));
    T_ASSERT(SFileCloseArchive(archive));
    T_ASSERT(SFileOpenArchive(path, 0, 0, &archive));
    T_ASSERT(CM_ReadInfoInto(archive, &info, false));
    SFileCloseArchive(archive);

    T_EQ(info.fileFormat, 39u);
    T_EQ(info.gameVersionMajor, 3u);
    T_EQ(info.gameVersionBuild, 24371u);
    T_ASSERT(info.loadingScreenModel && !strcmp(info.loadingScreenModel, "LoadingScreen.mdx"));
    T_ASSERT(info.soundEnvironment && !strcmp(info.soundEnvironment, "Dungeon"));
    T_EQ(info.supportedModes, 7u);
    T_EQ(info.defaultZoomOverride, 1250u);
    T_EQ(info.minimumZoomOverride, 1250u);
    T_ASSERT(info.players[0].used && info.players[1].used);
    T_ASSERT(info.players[0].playerName && !strcmp(info.players[0].playerName, "West"));
    T_ASSERT(fabsf(info.players[0].startingPosition.x - 7104.0f) < 0.01f);
    T_ASSERT(fabsf(info.players[1].startingPosition.x + 7104.0f) < 0.01f);
    T_EQ(info.num_teams, 2u);
    T_EQ(info.num_upgradeAvailabilities, 1u);
    CM_FreeMapInfo(&info);

    /* Truncated file with huge player count must return false cleanly without looping. */
    {
        uint8_t bad[256];
        uint8_t *q = bad;
        w3i39_put_u32(&q, 33); w3i39_put_u32(&q, 1); w3i39_put_u32(&q, 6100);
        w3i39_put_u32(&q, 2); w3i39_put_u32(&q, 0); w3i39_put_u32(&q, 4); w3i39_put_u32(&q, 1);
        w3i39_put_str(&q, "M"); w3i39_put_str(&q, "A"); w3i39_put_str(&q, "D"); w3i39_put_str(&q, "R");
        FOR_LOOP(i, 8) w3i39_put_f32(&q, 0.0f);
        FOR_LOOP(i, 4) w3i39_put_u32(&q, 0);
        w3i39_put_u32(&q, 32); w3i39_put_u32(&q, 32); w3i39_put_u32(&q, 0); w3i39_put_u8(&q, 'L');
        w3i39_put_u32(&q, 0); w3i39_put_str(&q, ""); w3i39_put_str(&q, ""); w3i39_put_str(&q, ""); w3i39_put_str(&q, "");
        w3i39_put_u32(&q, 0); w3i39_put_str(&q, ""); w3i39_put_str(&q, ""); w3i39_put_str(&q, ""); w3i39_put_str(&q, "");
        w3i39_put_u32(&q, 0); w3i39_put_f32(&q, 0.0f); w3i39_put_f32(&q, 0.0f); w3i39_put_f32(&q, 0.0f);
        w3i39_put_u32(&q, 0); w3i39_put_u32(&q, 0); w3i39_put_str(&q, ""); w3i39_put_u8(&q, 'L'); w3i39_put_u32(&q, 0);
        w3i39_put_u32(&q, 0); w3i39_put_u32(&q, 0); w3i39_put_u32(&q, 0);
        w3i39_put_u32(&q, 0); w3i39_put_u32(&q, 0); w3i39_put_u32(&q, 0);
        w3i39_put_u32(&q, 500u); /* impossible: 0 bytes remain */
        memset(&info, 0, sizeof(info));
        T_ASSERT(SFileCreateArchive(bad_path, 0, 16, &archive));
        T_ASSERT(SFileAddFileFromBuffer(archive, "war3map.w3i", bad, (uint32_t)(q - bad)));
        T_ASSERT(SFileCloseArchive(archive));
        T_ASSERT(SFileOpenArchive(bad_path, 0, 0, &archive));
        T_ASSERT(!CM_ReadInfoInto(archive, &info, true));
        SFileCloseArchive(archive);
        CM_FreeMapInfo(&info);
    }
}

/* Map selection stops after teams. Full loading must still reject a damaged optional table. */
TEST(wc3_w3i_v39, setup_stops_before_invalid_random_items) {
    cstring_t path = Test_TempPath("w3i-v39-short-items.mpq");
    handle_t archive = NULL;
    uint8_t buf[1024];
    size_t len = w3i39_build_valid(buf);
    buf[len - 4] = 1; /* one random item table, no bytes left for it */
    T_ASSERT(SFileCreateArchive(path, 0, 16, &archive));
    T_ASSERT(SFileAddFileFromBuffer(archive, "war3map.w3i", buf, (uint32_t)len));
    T_ASSERT(SFileCloseArchive(archive));
    T_ASSERT(SFileOpenArchive(path, 0, 0, &archive));
    mapInfo_t setup = { 0 }, full = { 0 };
    T_ASSERT(CM_ReadInfoInto(archive, &setup, true));
    T_EQ(setup.num_teams, 2u);
    T_EQ(setup.num_upgradeAvailabilities, 0u);
    T_ASSERT(!CM_ReadInfoInto(archive, &full, false));
    T_EQ(full.num_upgradeAvailabilities, 1u);
    T_EQ(full.num_randomItems, 0u);
    CM_FreeMapInfo(&setup);
    CM_FreeMapInfo(&full);
    SFileCloseArchive(archive);
}

TEST(wc3_w3i_v39, reads_v13_unit_placements_for_format_39_maps) {
    cstring_t path = Test_TempPath("units-v13-f39.mpq");
    handle_t archive = NULL;
    uint8_t units[16 + 2 * 131];
    uint8_t *p = units;
    doodad_t *saved_doodads;
    mapInfo_t saved_info;
    uint32_t count = 0;

    memset(units, 0, sizeof(units));
    memcpy(p, "W3do", 4); p += 4;
    w3i39_put_u32(&p, 13); w3i39_put_u32(&p, 11); w3i39_put_u32(&p, 2);
    FOR_LOOP(i, 2) {
        w3i39_put_u32(&p, MAKEFOURCC('s','l','o','c'));
        w3i39_put_u32(&p, i);
        w3i39_put_f32(&p, i == 0 ? 7104.0f : -7104.0f); w3i39_put_f32(&p, 2176.0f); w3i39_put_f32(&p, 0.0f);
        w3i39_put_f32(&p, 0.0f);
        w3i39_put_f32(&p, 1.0f); w3i39_put_f32(&p, 1.0f); w3i39_put_f32(&p, 1.0f);
        w3i39_put_u32(&p, MAKEFOURCC('s','l','o','c')); /* skin */
        w3i39_put_u32(&p, 0xffffffffu); /* v13 format-39 color/tint */
        w3i39_put_u8(&p, 2);            /* flags */
        w3i39_put_u32(&p, i);           /* player */
        w3i39_put_u8(&p, 0); w3i39_put_u8(&p, 0);
        w3i39_put_u32(&p, 0xffffffffu); w3i39_put_u32(&p, 0xffffffffu); w3i39_put_u32(&p, 0xffffffffu);
        w3i39_put_u32(&p, 0);           /* item sets */
        w3i39_put_u32(&p, 0); w3i39_put_f32(&p, -1.0f);
        w3i39_put_u32(&p, 1); w3i39_put_u32(&p, 0); w3i39_put_u32(&p, 0); w3i39_put_u32(&p, 0);
        w3i39_put_u32(&p, 0); w3i39_put_u32(&p, 0); /* inv, abils */
        w3i39_put_u32(&p, 0); w3i39_put_u32(&p, 0xffffffffu); /* rflag=0 + level */
        w3i39_put_u32(&p, 0xffffffffu); w3i39_put_u32(&p, 0xffffffffu); w3i39_put_u32(&p, 10 + i);
        w3i39_put_u32(&p, 0); w3i39_put_u32(&p, 0); w3i39_put_u32(&p, 0); /* v13 format-39 tail */
    }
    T_EQ((size_t)(p - units), sizeof(units));
    T_ASSERT(SFileCreateArchive(path, 0, 16, &archive));
    T_ASSERT(SFileAddFileFromBuffer(archive, "war3mapUnits.doo", units, (uint32_t)sizeof(units)));
    T_ASSERT(SFileCloseArchive(archive));
    T_ASSERT(SFileOpenArchive(path, 0, 0, &archive));

    saved_doodads = world.doodads;
    saved_info = world.info;
    world.doodads = NULL;
    memset(&world.info, 0, sizeof(world.info));
    world.info.fileFormat = 39;
    CM_ReadUnitDoodads(archive);
    SFileCloseArchive(archive);

    for (doodad_t *d = world.doodads; d; d = d->next) {
        T_EQ(d->doodID, MAKEFOURCC('s','l','o','c'));
        count++;
    }
    T_EQ(count, 2u);
    while (world.doodads) {
        doodad_t *next = world.doodads->next;
        CM_FreeDoodadPlacementData(world.doodads);
        gi.MemFree(world.doodads);
        world.doodads = next;
    }
    world.doodads = saved_doodads;
    world.info = saved_info;
}
#endif
