/*
 * test_mpq_raw_sector.c - a sector of a compressed file that the archive stores as it is (common/mpq.c,
 * Mpq_ReadSectors). A sector is compressed only when that makes it smaller; one stored at its full size is the
 * file's own bytes. When those bytes begin like a compressed sector (a map inside an archive whose inner file's zlib
 * stream falls on a sector's start, as build/tests/tests.mpq's Maps/Launch-newmap.w3x did), the reader inflated them
 * and gave the file back short.
 */
#include "common/mpq.h"
#include "shared/test.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <zlib.h>

#define RS_SECTOR 4096 // bytes; the writer's sector size (header shift 3)
#define RS_INNER 370   // bytes; what the stream at the sector's start inflates to, as the map's script did

TEST(mpq_raw_sector, a_stored_sector_that_begins_with_a_zlib_stream_reads_whole) {
    static uint8_t input[3 * RS_SECTOR], output[3 * RS_SECTOR];
    uint8_t inner[RS_INNER];
    char path[512];
    uLongf packed = RS_SECTOR - 1;
    uint32_t read = 0, seed = 12345;
    handle_t archive, file;
    snprintf(path, sizeof(path), "%s", Test_TempPath("mpq-raw-sector-XXXXXX"));
    int const fd = mkstemp(path);
    T_ASSERT(fd >= 0);
    close(fd);
    /* sector 0: the compression byte and a whole zlib stream, then bytes zlib cannot shrink; sectors 1 and 2 shrink,
     * so the file is stored compressed by sectors */
    memset(inner, 'j', sizeof(inner));
    FOR_LOOP(i, RS_SECTOR) input[i] = (uint8_t)((seed = seed * 1103515245u + 12345u) >> 16);
    input[0] = 0x02;
    T_EQ(compress2(input + 1, &packed, inner, sizeof(inner), Z_DEFAULT_COMPRESSION), Z_OK);
    memset(input + RS_SECTOR, 'A', 2 * RS_SECTOR);
    T_ASSERT(SFileCreateArchive(path, 0, 16, &archive));
    T_ASSERT(SFileAddFileFromBuffer(archive, "Maps\\Inner.w3x", input, sizeof(input)));
    T_ASSERT(SFileCloseArchive(archive));
    T_ASSERT(SFileOpenArchive(path, 0, 0, &archive));
    T_ASSERT(SFileOpenFileEx(archive, "Maps\\Inner.w3x", 0, &file));
    T_EQ(SFileGetFileSize(file, NULL), sizeof(input));
    T_ASSERT(SFileReadFile(file, output, sizeof(output), &read, NULL));
    T_EQ(read, sizeof(input));
    T_ASSERT(!memcmp(input, output, sizeof(input)));
    SFileCloseFile(file);
    SFileCloseArchive(archive);
    unlink(path);
}
