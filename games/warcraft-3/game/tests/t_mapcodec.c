/* Map-file codecs (games/warcraft-3/common/w3_*.c): every file of every generated fixture map reads and writes back
 * byte for byte, a saved archive holds the same files, and the decoded structs carry the authored fields. The game's
 * own unit placement reader places the same units. The codec maps come from tools/wc3fixturegen.py (codec-*); the
 * engine runs these in its ROC and TFT shards. See docs/editor.md. */
#include "../g_local.h"
#include "t_utils.h"

#ifdef BZ_TESTS
#include "shared/test.h"
#include "common/mpq.h"
#include "games/warcraft-3/common/w3_mapdoc.h"

#define MAPCODEC_HM3W_SIZE 512 // bytes; the HM3W header World Editor writes before a map's MPQ header

/* Every map test-assets generates: the launch, transport and fixed-settings maps, the terrain and overlay maps, the
 * map saved through the codecs, the maps the map editor's New Map makes, the codec maps of each w3i format and the map
 * editor's pathing maps of both editions. */
static cstring_t const mapcodec_fixtures[] = {
    "Maps\\Transport.w3m",
    "Maps\\FixedSettings.w3m",
    "Maps\\SlotList-forces.w3m",
    "Maps\\SlotList-plain.w3m",
    "Maps\\Launch-lobby.w3m",
    "Maps\\Launch-direct.w3m",
    "Maps\\Launch-saved.w3m",
    "Maps\\Launch-script.w3m",
    "Maps\\Launch-newmap.w3m",
    "Maps\\Launch-newmap.w3x",
    "Maps\\MapOverlay.w3x",
    "Maps\\Campaign\\Human03.w3m",
    "Maps\\FrozenThrone\\Campaign\\NightElfX04.w3x",
    "Maps\\Codec\\RoC.w3m",
    "Maps\\Codec\\TFT.w3x",
    "Maps\\Codec\\F28.w3x",
    "Maps\\Codec\\F31.w3x",
    "Maps\\Codec\\F32.w3x",
    "Maps\\Codec\\F33.w3x",
    "Maps\\Editor\\Pathing.w3m",
    "Maps\\Editor\\Pathing.w3x",
};

static bool mapcodec_open_bytes(w3MapDoc_t *doc, uint8_t const *bytes, uint32_t size, cstring_t name) {
    char err[160] = "";
    bool const ok = W3Map_Open(doc, bytes, size, err, sizeof(err));
    if (!ok) fprintf(stderr, "mapcodec: %s: %s\n", name, err);
    T_ASSERT(ok);
    if (ok) W3Map_Decode(doc);
    return ok;
}

/* A fixture map from the test data, opened and decoded. */
static bool mapcodec_open(w3MapDoc_t *doc, cstring_t path) {
    uint32_t size = 0;
    handle_t bytes = Game_ReadFile(path, &size);
    memset(doc, 0, sizeof(*doc));
    T_NOT_NULL(bytes);
    if (!bytes) return fprintf(stderr, "mapcodec: %s is not in the fixture data\n", path), false;
    bool const ok = mapcodec_open_bytes(doc, bytes, size, path);
    gi.MemFree(bytes);
    return ok;
}

/* A map saved to disk, opened again from its bytes. */
static bool mapcodec_reopen(w3MapDoc_t *doc, cstring_t path, uint8_t **bytes, uint32_t *size) {
    FILE *f = fopen(path, "rb");
    long length = -1;
    *bytes = NULL, *size = 0;
    if (f && !fseek(f, 0, SEEK_END)) length = ftell(f);
    if (f && length > 0 && !fseek(f, 0, SEEK_SET) && (*bytes = malloc((size_t)length)))
        *size = (uint32_t)fread(*bytes, 1, (size_t)length, f);
    if (f) fclose(f);
    T_EQ(*size, (uint32_t)length);
    memset(doc, 0, sizeof(*doc));
    return *size && mapcodec_open_bytes(doc, *bytes, *size, path);
}

static bool mapcodec_same_bytes(w3MapFile_t const *a, w3MapFile_t const *b) {
    if (!a || !b || ARRAY_COUNT(a->bytes) != ARRAY_COUNT(b->bytes)) return false;
    return !memcmp(a->bytes, b->bytes, ARRAY_COUNT(a->bytes));
}

/* The trigger strings' tail is what follows the last "}": a newline at most. Every other codec reads its whole file. */
static bool mapcodec_tail_ok(w3MapFile_t const *file) {
    w3FileHead_t const *head = file->data;
    FOR_LOOP(i, ARRAY_COUNT(head->tail))
        if (file->kind != W3F_WTS || (head->tail[i] != '\r' && head->tail[i] != '\n')) return false;
    return true;
}

static void mapcodec_check_file(cstring_t map, w3MapFile_t *file) {
    if (file->kind == W3F_RAW) return;
    T_NOT_NULL(file->data);
    if (!file->data) return (void)fprintf(stderr, "mapcodec: %s %s: %s\n", map, file->name, file->note);
    T_ASSERT(mapcodec_tail_ok(file));
    bool const same = W3Map_RoundTrips(file);
    if (!same) fprintf(stderr, "mapcodec: %s %s: %s\n", map, file->name, file->note);
    T_ASSERT(same);
}

/* Save doc, open the saved archive and compare every file and the prefix with the original bytes. */
static void mapcodec_check_saved(w3MapDoc_t *doc, cstring_t map, cstring_t name) {
    cstring_t path = Test_TempPath(name);
    char err[160] = "";
    w3MapDoc_t saved;
    uint8_t *bytes;
    uint32_t size;
    bool const ok = W3Map_Save(doc, path, err, sizeof(err));
    if (!ok) fprintf(stderr, "mapcodec: saving %s: %s\n", map, err);
    T_ASSERT(ok);
    if (ok && mapcodec_reopen(&saved, path, &bytes, &size)) {
        T_EQ(ARRAY_COUNT(saved.files), ARRAY_COUNT(doc->files));
        uint32_t const head = ARRAY_COUNT(doc->prefix);
        T_ASSERT(ARRAY_COUNT(saved.prefix) == head && (!head || !memcmp(saved.prefix, doc->prefix, head)));
        T_EQ(saved.held, ARRAY_COUNT(saved.files) + saved.dropped);
        FOR_EACH_ARRAY(w3MapFile_t, file, doc->files) {
            bool const same = mapcodec_same_bytes(file, W3Map_Find(&saved, file->name));
            if (!same) fprintf(stderr, "mapcodec: saved %s differs in %s\n", map, file->name);
            T_ASSERT(same);
        }
    }
    if (ok) W3Map_Free(&saved), free(bytes);
    remove(path);
}

TEST(wc3_mapcodec, every_fixture_map_file_round_trips) {
    FOR_LOOP(m, sizeof(mapcodec_fixtures) / sizeof(*mapcodec_fixtures)) {
        w3MapDoc_t doc;
        if (!mapcodec_open(&doc, mapcodec_fixtures[m])) continue;
        T_ASSERT(doc.listed);
        T_EQ(doc.held, ARRAY_COUNT(doc.files) + doc.dropped);
        FOR_EACH_ARRAY(w3MapFile_t, file, doc.files) mapcodec_check_file(mapcodec_fixtures[m], file);
        mapcodec_check_saved(&doc, mapcodec_fixtures[m], "mapcodec-saved.w3x");
        W3Map_Free(&doc);
    }
}

/* A codec map holds a file of every kind, and the launch map saved through the codecs holds what Launch-direct does. */
TEST(wc3_mapcodec, codec_maps_hold_every_kind_and_the_saved_launch_map_matches) {
    w3MapDoc_t doc, direct, saved;
    uint32_t kinds = 0;
    if (mapcodec_open(&doc, "Maps\\Codec\\TFT.w3x")) {
        FOR_EACH_ARRAY(w3MapFile_t, file, doc.files) kinds |= 1u << file->kind;
        T_EQ(kinds, (1u << W3F_COUNT) - 1);
        T_EQ(W3Map_Find(&doc, "war3mapImported\\Readme.txt")->kind, W3F_RAW);
        T_EQ(W3Map_Find(&doc, "Sounds\\Custom.txt")->kind, W3F_RAW);
        W3Map_Free(&doc);
    }
    if (mapcodec_open(&direct, "Maps\\Launch-direct.w3m") && mapcodec_open(&saved, "Maps\\Launch-saved.w3m")) {
        T_EQ(ARRAY_COUNT(saved.files), ARRAY_COUNT(direct.files));
        FOR_EACH_ARRAY(w3MapFile_t, file, direct.files)
            T_ASSERT(mapcodec_same_bytes(file, W3Map_Find(&saved, file->name)));
    }
    W3Map_Free(&direct), W3Map_Free(&saved);
}

static void *mapcodec_data(w3MapDoc_t *doc, cstring_t name) {
    w3MapFile_t *file = W3Map_Find(doc, name);
    T_NOT_NULL(file);
    T_NOT_NULL(file ? file->data : NULL);
    return file ? file->data : NULL;
}

TEST(wc3_mapcodec, tft_codec_map_decodes_authored_fields) {
    w3MapDoc_t doc;
    if (!mapcodec_open(&doc, "Maps\\Codec\\TFT.w3x")) return;
    w3iFile_t *info = mapcodec_data(&doc, "war3map.w3i");
    unitsFile_t *units = mapcodec_data(&doc, "war3mapUnits.doo");
    dooFile_t *doo = mapcodec_data(&doc, "war3map.doo");
    objFile_t *w3u = mapcodec_data(&doc, "war3map.w3u");
    wtsFile_t *wts = mapcodec_data(&doc, "war3map.wts");
    if (info) {
        T_EQ(info->format, 25u);
        T_STREQ(info->name, "Codec fixture (TFT)");
        T_FEQ(info->fogStart, 1000.5f, 0.0f);
        T_EQ(ARRAY_COUNT(info->playerList), 3u);
        T_EQ(info->playerList[2].race, 4u);
        T_ASSERT(info->hasUpg && info->hasTech && info->hasUnits && info->hasItems);
        T_EQ(info->unitTables[0].rows[0].ids[1], MAKEFOURCC('r','a','t','c'));
        T_EQ(ARRAY_COUNT(info->itemTables[0].sets), 2u);
        T_EQ(info->itemTables[0].sets[0].items[1].id, MAKEFOURCC('r','d','e','1'));
        T_EQ(ARRAY_COUNT(info->itemTables[0].sets[1].items), 0u);
    }
    if (units && ARRAY_COUNT(units->units) == 6) {
        T_EQ(units->units[0].stats[2], 22u);
        T_EQ(units->units[0].abilities[0].id, MAKEFOURCC('A','H','b','z'));
        T_EQ(ARRAY_COUNT(units->units[1].drops), 2u);
        T_EQ(units->units[2].randPos, 1u);
        T_EQ(ARRAY_COUNT(units->units[3].randTable), 2u);
        /* A random flag outside 0 to 2 (641, as on a retail gold mine) carries no data: the next unit reads whole. */
        T_EQ(units->units[4].random, 641u);
        T_EQ(units->units[5].random, 641u);
        T_EQ(units->units[5].id, MAKEFOURCC('s','l','o','c'));
        T_EQ(units->units[5].editorId, 205u);
    }
    T_EQ(units ? ARRAY_COUNT(units->units) : 0, 6u);
    if (doo) {
        T_EQ(doo->doodads[1].drops[0].items[1].id, MAKEFOURCC('r','d','e','1'));
        T_ASSERT(doo->hasSpecial);
        T_EQ(ARRAY_COUNT(doo->specials), 2u);
        T_EQ(doo->specials[1].id, MAKEFOURCC('D','0','0','1'));
    }
    if (w3u) {
        T_EQ(w3u->original[0].sets[0].mods[1].value.i, 500);
        T_EQ(w3u->custom[0].id, MAKEFOURCC('h','0','0','0'));
        T_STREQ(w3u->custom[0].sets[0].mods[0].value.s, "Knight");
    }
    if (wts && ARRAY_COUNT(wts->strings) == 5) {
        T_EQ(wts->strings[3].id, 11u);
        T_STREQ(wts->strings[3].text, "");
        T_STREQ(wts->strings[2].text, "First line\r\nsecond line");
        T_ASSERT(strstr(wts->strings[1].lead, "// author") != NULL);
    }
    T_EQ(wts ? ARRAY_COUNT(wts->strings) : 0, 5u);
    W3Map_Free(&doc);
}

/* The game's own reader (world_placements.inc, in CM_LoadMap's order: map info, then war3mapUnits.doo) places every unit of
 * the codec maps, the gold mine and start location whose random flag 641 carries no data included. The reader used to
 * reject that flag and stop, so retail (4)Roundabout.w3x got 2 of its 144 units and these maps 4 of their 6. */
TEST(wc3_mapcodec, game_reader_places_units_after_random_flags_without_data) {
    static cstring_t const maps[] = { "Maps\\Codec\\RoC.w3m", "Maps\\Codec\\TFT.w3x", "Maps\\Codec\\F31.w3x" };
    /* tools/wc3fixturegen.py codec_units: unit n has editor ID 200 + n at (-500 + 150n, 300 - 40n). */
    static struct { uint32_t id, player, random; } const placed[] = {
        { MAKEFOURCC('H','p','a','l'), 0, ~0u },
        { MAKEFOURCC('h','f','o','o'), 0, 0 },
        { MAKEFOURCC('n','f','o','d'), 12, 1 },
        { MAKEFOURCC('n','m','r','l'), 12, 2 },
        { MAKEFOURCC('n','g','o','l'), 15, 641 },
        { MAKEFOURCC('s','l','o','c'), 1, 641 },
    };
    uint32_t const count = sizeof(placed) / sizeof(*placed);
    struct world_state const saved = world;
    FOR_LOOP(m, sizeof(maps) / sizeof(*maps)) {
        uint32_t size = 0, seen = 0;
        handle_t bytes = Game_ReadFile(maps[m], &size), archive = NULL;
        T_ASSERT(bytes && SFileOpenArchiveFromMemory(bytes, size, 0, &archive));
        if (!archive) {
            gi.MemFree(bytes);
            continue;
        }
        memset(&world, 0, sizeof(world));
        CM_ReadInfo(archive);
        CM_ReadUnitDoodads(archive);
        SFileCloseArchive(archive), gi.MemFree(bytes);
        while (world.doodads) {
            doodad_t *d = world.doodads;
            uint32_t const n = d->unitID - 200;
            world.doodads = d->next;
            T_ASSERT(n < count);
            if (n < count) {
                seen |= 1u << n;
                T_EQ(d->doodID, placed[n].id);
                T_EQ(d->player, placed[n].player);
                T_EQ(d->randomUnitFlag, placed[n].random);
                T_FEQ(d->position.x, -500.0f + 150.0f * n, 0.0f);
                T_FEQ(d->position.y, 300.0f - 40.0f * n, 0.0f);
            }
            CM_W3FreeDoodadPlacement(d);
            gi.MemFree(d);
        }
        if (seen != (1u << count) - 1) fprintf(stderr, "mapcodec: %s placed units 0x%x\n", maps[m], seen);
        T_EQ(seen, (1u << count) - 1);
        CM_FreeMapInfo(&world.info);
    }
    world = saved;
}

static uint32_t mapcodec_layout(w3MapDoc_t *doc, cstring_t name) {
    w3FileHead_t const *head = mapcodec_data(doc, name);
    return head ? head->layout : ~0u;
}

/* Layouts follow the map's w3i: 1.31 cameras have local rotations, 1.32 placements skins, w3d version 2 levels. */
TEST(wc3_mapcodec, layouts_follow_the_saving_game_version) {
    w3MapDoc_t roc, f28, f31, f33;
    w3iFile_t *info;
    objFile_t *skin;
    if (mapcodec_open(&roc, "Maps\\Codec\\RoC.w3m")) {
        T_EQ(roc.ctx.format, 18u);
        T_EQ(mapcodec_layout(&roc, "war3map.w3d"), 0u);
        T_EQ(mapcodec_layout(&roc, "war3map.w3a"), (uint32_t)W3L_EXT);
        T_ASSERT((info = mapcodec_data(&roc, "war3map.w3i")) && !info->hasItems);
    }
    if (mapcodec_open(&f28, "Maps\\Codec\\F28.w3x")) {
        T_EQ(f28.ctx.game, 131u);
        T_EQ(mapcodec_layout(&f28, "war3map.doo"), 0u);
        T_EQ(mapcodec_layout(&f28, "war3map.w3c"), (uint32_t)W3L_LOCAL);
        T_EQ(mapcodec_layout(&f28, "war3map.w3d"), (uint32_t)W3L_EXT);
        T_ASSERT((info = mapcodec_data(&f28, "war3map.w3i")) && !info->hasUpg);
    }
    if (mapcodec_open(&f31, "Maps\\Codec\\F31.w3x")) {
        T_EQ(f31.ctx.game, 132u);
        T_EQ(mapcodec_layout(&f31, "war3map.doo"), (uint32_t)W3L_SKIN);
        T_EQ(mapcodec_layout(&f31, "war3mapUnits.doo"), (uint32_t)W3L_SKIN);
        T_EQ(mapcodec_layout(&f31, "war3map.w3c"), (uint32_t)W3L_LOCAL);
        T_ASSERT((skin = mapcodec_data(&f31, "war3mapSkin.w3u")) && ARRAY_COUNT(skin->custom[0].sets) == 2);
    }
    if (mapcodec_open(&f33, "Maps\\Codec\\F33.w3x")) {
        w3eFile_t *w3e = mapcodec_data(&f33, "war3map.w3e");
        T_ASSERT((info = mapcodec_data(&f33, "war3map.w3i")) && info->zoomMin == 1000);
        T_EQ(w3e ? ARRAY_COUNT(w3e->verts12) : 0, 25u);
    }
    /* A placement file whose layout disagrees with its w3i reads with the other layout when that one is exact. */
    w3MapFile_t *skinned = W3Map_Find(&f31, "war3map.doo"), *plain = W3Map_Find(&f28, "war3map.doo");
    char err[160];
    if (skinned && plain) {
        dooFile_t *a = W3_DecodeFile(W3F_DOO, skinned->bytes, ARRAY_COUNT(skinned->bytes), &f28.ctx, err, sizeof(err));
        dooFile_t *b = W3_DecodeFile(W3F_DOO, plain->bytes, ARRAY_COUNT(plain->bytes), &f31.ctx, err, sizeof(err));
        T_EQ(a ? a->head.layout : ~0u, (uint32_t)W3L_SKIN);
        T_EQ(b ? b->head.layout : ~0u, 0u);
        W3_FreeFile(W3F_DOO, a), W3_FreeFile(W3F_DOO, b);
    }
    W3Map_Free(&roc), W3Map_Free(&f28), W3Map_Free(&f31), W3Map_Free(&f33);
}

/* A copy of a file's bytes with one 32-bit word replaced. */
static uint8_t *mapcodec_patched(w3MapFile_t const *file, uint32_t at, uint32_t word) {
    uint8_t *bytes = malloc(ARRAY_COUNT(file->bytes));
    memcpy(bytes, file->bytes, ARRAY_COUNT(file->bytes));
    memcpy(bytes + at, &word, sizeof(word));
    return bytes;
}

/* Files a codec cannot read are refused with a reason; a document keeps them byte for byte and saves them as read. */
TEST(wc3_mapcodec, unreadable_files_stay_raw_and_save_unchanged) {
    w3MapDoc_t doc;
    char err[160] = "";
    if (!mapcodec_open(&doc, "Maps\\Codec\\TFT.w3x")) return;
    w3MapFile_t *doo = W3Map_Find(&doc, "war3map.doo"), *w3u = W3Map_Find(&doc, "war3map.w3u");
    /* Reforged's doo version 13 and an unknown modification type. */
    uint8_t *v13 = mapcodec_patched(doo, 4, 13), *type7 = mapcodec_patched(w3u, 24, 7);
    T_NULL(W3_DecodeFile(W3F_DOO, v13, ARRAY_COUNT(doo->bytes), &doc.ctx, err, sizeof(err)));
    T_NULL(W3_DecodeFile(W3F_W3U, type7, ARRAY_COUNT(w3u->bytes), &doc.ctx, err, sizeof(err)));
    T_ASSERT(strstr(err, "type 7") != NULL);
    free(v13), free(type7);
    /* Writers refuse a struct that no longer matches its counts or its text. */
    w3eFile_t *w3e = mapcodec_data(&doc, "war3map.w3e");
    wtsFile_t *wts = mapcodec_data(&doc, "war3map.wts");
    uint8_t *out;
    uint32_t size;
    if (w3e) {
        w3e->width--;
        T_ASSERT(!W3_EncodeFile(W3F_W3E, w3e, &out, &size, err, sizeof(err)));
        w3e->width++;
    }
    if (wts) {
        wts->strings[0].id = 99;
        T_ASSERT(!W3_EncodeFile(W3F_WTS, wts, &out, &size, err, sizeof(err)));
        wts->strings[0].id = 1;
    }
    W3Map_Free(&doc);
    /* A truncated w3i stays raw with its reason, the other files still decode, and the save keeps its bytes. */
    if (!mapcodec_open(&doc, "Maps\\Codec\\TFT.w3x")) return;
    w3MapFile_t *info = W3Map_Find(&doc, "war3map.w3i");
    W3_FreeFile(W3F_W3I, info->data), info->data = NULL, ARRAY_COUNT(info->bytes) /= 2;
    W3Map_Decode(&doc);
    T_NULL(W3Map_Find(&doc, "war3map.w3i")->data);
    T_NOT_NULL(W3Map_Find(&doc, "war3mapUnits.doo")->data);
    T_NULL(W3_DecodeFile(W3F_W3I, info->bytes, ARRAY_COUNT(info->bytes), NULL, info->note, sizeof(info->note)));
    T_ASSERT(info->note[0] != '\0');
    mapcodec_check_saved(&doc, "truncated w3i", "mapcodec-truncated.w3x");
    W3Map_Free(&doc);
}

/* 76 of the 187 German 1.29.2 maps start war3map.wts with UTF-8's mark re-encoded through CP1252, the Polish ones
 * through CP1250. The first STRING line after it went unseen, so its entry merged into the next and the next number
 * was lost: RagingStream.w3x's suggested players, TRIGSTR_002, resolved to nothing. Every mark keeps both entries. */
TEST(wc3_mapcodec, trigger_strings_after_a_reencoded_byte_order_mark) {
    static cstring_t const marks[] = { "", "\xEF\xBB\xBF", "\xC3\xAF\xC2\xBB\xC2\xBF", "\xC4\x8F\xC2\xBB\xC5\xBC" };
    static cstring_t const entries = "STRING 1\r\n{\r\nName\r\n}\r\n\r\nSTRING 2\r\n{\r\n3v3\r\n}\r\n";
    FOR_LOOP(m, sizeof(marks) / sizeof(*marks)) {
        char text[160], err[160] = "";
        uint8_t *out = NULL;
        uint32_t size = 0;
        int const n = snprintf(text, sizeof(text), "%s%s", marks[m], entries);
        wtsFile_t *wts = W3_DecodeFile(W3F_WTS, (uint8_t const *)text, (uint32_t)n, NULL, err, sizeof(err));
        T_NOT_NULL(wts);
        if (!wts) continue;
        T_EQ(ARRAY_COUNT(wts->strings), 2u);
        if (ARRAY_COUNT(wts->strings) == 2) {
            T_EQ(wts->strings[0].id, 1u);
            T_STREQ(wts->strings[0].text, "Name");
            T_EQ(wts->strings[1].id, 2u);
            T_STREQ(wts->strings[1].text, "3v3");
        }
        T_ASSERT(W3_EncodeFile(W3F_WTS, wts, &out, &size, err, sizeof(err)));
        T_ASSERT(size == (uint32_t)n && out && !memcmp(out, text, size));
        free(out), W3_FreeFile(W3F_WTS, wts);
    }
}

/* A map with World Editor's 512-byte HM3W header keeps it when saved: a save writes the header from war3map.w3i, as
 * World Editor does (docs/editor/map-header.md), and this one is World Editor's for the codec fixture's war3map.w3i,
 * its name, flags 0x8C04 and 2 user slots of its 3 players (tools/wc3fixturegen.py codec_w3i). */
TEST(wc3_mapcodec, hm3w_header_is_kept_on_save) {
    uint32_t size = 0;
    uint32_t const flags = 0x8C04, players = 2;
    handle_t archive = Game_ReadFile("Maps\\Codec\\TFT.w3x", &size);
    T_NOT_NULL(archive);
    if (!archive) return;
    uint8_t *bytes = calloc(1, MAPCODEC_HM3W_SIZE + size);
    w3MapDoc_t doc;
    memcpy(bytes, "HM3W\0\0\0\0Codec fixture (TFT)", 27); /* then the name's NUL, the flags and the players */
    memcpy(bytes + 28, &flags, 4), memcpy(bytes + 32, &players, 4);
    memcpy(bytes + MAPCODEC_HM3W_SIZE, archive, size);
    gi.MemFree(archive);
    if (mapcodec_open_bytes(&doc, bytes, MAPCODEC_HM3W_SIZE + size, "HM3W map")) {
        T_EQ(ARRAY_COUNT(doc.prefix), (uint32_t)MAPCODEC_HM3W_SIZE);
        mapcodec_check_saved(&doc, "HM3W map", "mapcodec-hm3w.w3x");
    }
    W3Map_Free(&doc);
    free(bytes);
}

/* An edit to one decoded file is saved; every other file stays as it was read. */
TEST(wc3_mapcodec, edited_map_info_is_saved_and_the_rest_kept) {
    w3MapDoc_t doc, saved;
    char err[160] = "";
    uint8_t *bytes;
    uint32_t size;
    cstring_t path = Test_TempPath("mapcodec-edited.w3m");
    if (!mapcodec_open(&doc, "Maps\\Launch-direct.w3m")) return;
    w3iFile_t *info = mapcodec_data(&doc, "war3map.w3i");
    if (info) free(info->name), info->name = strdup("Edited launch map");
    T_ASSERT(info && W3Map_Save(&doc, path, err, sizeof(err)));
    if (info && mapcodec_reopen(&saved, path, &bytes, &size)) {
        w3iFile_t *read = mapcodec_data(&saved, "war3map.w3i");
        T_STREQ(read ? read->name : NULL, "Edited launch map");
        T_EQ(read ? ARRAY_COUNT(read->playerList) : 0, 5u);
        FOR_EACH_ARRAY(w3MapFile_t, file, doc.files)
            if (file->kind != W3F_W3I) T_ASSERT(mapcodec_same_bytes(file, W3Map_Find(&saved, file->name)));
        W3Map_Free(&saved), free(bytes);
    }
    remove(path);
    W3Map_Free(&doc);
}

TEST(wc3_mapcodec, archive_names_select_codecs) {
    T_EQ(W3_FileKind("war3map.w3i"), W3F_W3I);
    T_EQ(W3_FileKind("WAR3MAPUNITS.DOO"), W3F_UNITS);
    T_EQ(W3_FileKind("scripts/war3map.j"), W3F_J);
    T_EQ(W3_FileKind("war3mapSkin.w3a"), W3F_W3A);
    T_EQ(W3_FileKind("war3map.wtg"), W3F_WTG);
    T_EQ(W3_FileKind("war3mapMap.blp"), W3F_RAW);
    T_STREQ(W3_FileKindName(W3F_RAW), "raw");
    T_STREQ(W3_FileKindName(W3F_MMP), "mmp");
}

#endif /* BZ_TESTS */
