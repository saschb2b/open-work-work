#include "common/mpq.h"
#include "shared/test.h"
#include "mpq_test_key.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define MPQ_TEMP_PATH_SIZE 512 // bytes; Test_TempPath's own limit (TEST_TEMP_PATH_SIZE in shared/test.c)

/* A fresh scratch archive in this process's Test_TempPath directory. These tests used fixed /tmp/oww-mpq-* templates,
 * which a native Windows build reads as \tmp on the current drive: CI checks out on D:, which has none, so every
 * mkstemp failed there (it passed only on machines that happen to have C:\tmp). */
static int MpqTempFile(char path[MPQ_TEMP_PATH_SIZE], char const *name) {
    snprintf(path, MPQ_TEMP_PATH_SIZE, "%s", Test_TempPath(name));
    return mkstemp(path);
}

/* Retail encrypts uncompressed files per sector too; partial reads must decrypt
 * from the sector's start, not restart the cipher at the requested byte. */
TEST(mpq_compression, encrypted_raw_full_partial_and_seek_reads) {
    uint8_t input[9003], encrypted[9003], output[9003];
    uint32_t random = 0x12345678;
    for (uint32_t i = 0; i < sizeof(input); i++) {
        random ^= random << 13; random ^= random >> 17; random ^= random << 5;
        input[i] = (uint8_t)random;
    }
    for (unsigned variant = 0; variant < 4; variant++) {
        char path[MPQ_TEMP_PATH_SIZE];
        uint32_t header[8], block[4], key, read;
        handle_t archive, file;
        int fd = MpqTempFile(path, "mpq-encrypted-XXXXXX");
        T_ASSERT(fd >= 0); close(fd);
        T_ASSERT(SFileCreateArchive(path, 0, 16, &archive));
        T_ASSERT(SFileAddFileFromBuffer(archive, "image.blp", input, sizeof(input)));
        T_ASSERT(SFileCloseArchive(archive));
        FILE *fp = fopen(path, "r+b");
        T_NOT_NULL(fp);
        T_EQ(fread(header, sizeof(header), 1, fp), 1);
        T_EQ(fseek(fp, header[5], SEEK_SET), 0);
        T_EQ(fread(block, sizeof(block), 1, fp), 1);
        Mpq_TestDecryptBlock((uint8_t *)block, sizeof(block), 0xec83b3a3);
        T_EQ(block[3], 0x80000000u); /* incompressible, no offset table */
        block[3] |= 0x10000u; /* ENCRYPTED */
        if (variant & 1) block[3] |= 0x1000000u; /* SINGLE_UNIT */
        if (variant & 2) block[3] |= 0x20000u; /* FIX_KEY */
        key = Mpq_TestHashString("image.blp", 3);
        if (variant & 2) key = (key + block[0]) ^ sizeof(input);
        memcpy(encrypted, input, sizeof(input));
        if (variant & 1) Mpq_TestEncryptBlock(encrypted, sizeof(encrypted), key);
        else for (uint32_t pos = 0; pos < sizeof(encrypted); pos += 4096)
            Mpq_TestEncryptBlock(encrypted + pos, MIN(4096, sizeof(encrypted) - pos), key + pos / 4096);
        T_EQ(fseek(fp, block[0], SEEK_SET), 0);
        T_EQ(fwrite(encrypted, sizeof(encrypted), 1, fp), 1);
        Mpq_TestEncryptBlock((uint8_t *)block, sizeof(block), 0xec83b3a3);
        T_EQ(fseek(fp, header[5], SEEK_SET), 0);
        T_EQ(fwrite(block, sizeof(block), 1, fp), 1);
        fclose(fp);

        T_ASSERT(SFileOpenArchive(path, 0, 0, &archive));
        T_ASSERT(SFileOpenFileEx(archive, "image.blp", 0, &file));
        T_ASSERT(SFileReadFile(file, output, sizeof(output), &read, NULL));
        T_EQ(read, sizeof(input)); T_EQ(memcmp(output, input, read), 0);
        T_EQ(SFileSetFilePointer(file, 4093, NULL, SEEK_SET), 4093);
        T_ASSERT(SFileReadFile(file, output, 4109, &read, NULL));
        T_EQ(read, 4109); T_EQ(memcmp(output, input + 4093, read), 0);
        T_ASSERT(SFileReadFile(file, output, sizeof(output), &read, NULL));
        T_EQ(read, sizeof(input) - 8202); T_EQ(memcmp(output, input + 8202, read), 0);
        SFileCloseFile(file); SFileCloseArchive(archive); unlink(path);
    }
}

/* Our reader scans the whole table. Retail stops at the first free slot;
 * inspect the written table so a self-roundtrip cannot hide bad placement. */
TEST(mpq_compression, writer_retail_hash_probe) {
    char path[MPQ_TEMP_PATH_SIZE];
    char const *names[] = {"war3map.j", "war3map.w3e", "war3map.w3i"};
    uint32_t header[8], *hashes, count, i;
    handle_t archive;
    FILE *fp;
    int fd = MpqTempFile(path, "mpq-hash-XXXXXX");

    T_ASSERT(fd >= 0);
    close(fd);
    T_ASSERT(SFileCreateArchive(path, 0, 16, &archive));
    for (i = 0; i < 3; i++)
        T_ASSERT(SFileAddFileFromBuffer(archive, names[i], "test", 4));
    T_ASSERT(SFileCloseArchive(archive));
    fp = fopen(path, "rb");
    T_ASSERT(fp != NULL);
    T_EQ(fread(header, sizeof(header), 1, fp), 1);
    count = header[6];
    hashes = malloc(count * 16);
    T_ASSERT(hashes != NULL);
    T_EQ(fseek(fp, header[4], SEEK_SET), 0);
    T_EQ(fread(hashes, 16, count, fp), count);
    fclose(fp);
    unlink(path);
    Mpq_TestDecryptBlock((uint8_t *)hashes, count * 16, 0xc3af3770);
    for (i = 0; i < 3; i++) {
        uint32_t slot = Mpq_TestHashString(names[i], 0) & (count - 1);
        uint32_t probes;
        for (probes = 0; probes < count; probes++, slot = (slot + 1) & (count - 1)) {
            uint32_t *entry = hashes + slot * 4;
            T_ASSERT(entry[3] != 0xffffffff);
            if (entry[3] == 0xffffffff)
                break;
            if (entry[0] == Mpq_TestHashString(names[i], 1) &&
                entry[1] == Mpq_TestHashString(names[i], 2)) {
                T_EQ(entry[3], i);
                break;
            }
        }
        T_ASSERT(probes < count);
    }
    free(hashes);
}

TEST(mpq_compression, writer_retail_sector_layout) {
    char path[MPQ_TEMP_PATH_SIZE];
    uint8_t input[9001], output[9001];
    uint32_t header[8], block[4], offsets[4], read;
    handle_t archive, file;
    FILE *fp;
    int fd = MpqTempFile(path, "mpq-sectors-XXXXXX");

    T_ASSERT(fd >= 0);
    close(fd);
    memset(input, 'A', sizeof(input));
    input[4096] = 'B';
    input[8192] = 'C';
    T_ASSERT(SFileCreateArchive(path, 0, 16, &archive));
    T_ASSERT(SFileAddFileFromBuffer(archive, "war3map.j", input, sizeof(input)));
    T_ASSERT(SFileCloseArchive(archive));
    fp = fopen(path, "rb");
    T_ASSERT(fp != NULL);
    T_EQ(fread(header, sizeof(header), 1, fp), 1);
    T_EQ(fseek(fp, header[5], SEEK_SET), 0);
    T_EQ(fread(block, sizeof(block), 1, fp), 1);
    Mpq_TestDecryptBlock((uint8_t *)block, sizeof(block), 0xec83b3a3);
    T_EQ(block[3], 0x80000200u); /* sector-compressed, not SINGLE_UNIT */
    T_EQ(fseek(fp, block[0], SEEK_SET), 0);
    T_EQ(fread(offsets, sizeof(offsets), 1, fp), 1);
    fclose(fp);
    T_EQ(offsets[0], sizeof(offsets));
    T_ASSERT(offsets[0] < offsets[1] && offsets[1] < offsets[2]);
    T_ASSERT(offsets[2] < offsets[3]);
    T_EQ(offsets[3], block[1]);
    T_ASSERT(SFileOpenArchive(path, 0, 0, &archive));
    T_ASSERT(SFileOpenFileEx(archive, "war3map.j", 0, &file));
    T_ASSERT(SFileReadFile(file, output, sizeof(output), &read, NULL));
    T_EQ(read, sizeof(input));
    T_EQ(memcmp(input, output, sizeof(input)), 0);
    /* Repeated seeks hit the same cached sector, then cross into a different
     * one and revisit the original. All bytes must match the source. */
    for (int i = 0; i < 3; i++) {
        T_EQ(SFileSetFilePointer(file, 4000, NULL, SEEK_SET), 4000);
        T_ASSERT(SFileReadFile(file, output, 64, &read, NULL));
        T_EQ(read, 64); T_EQ(memcmp(output, input + 4000, read), 0);
    }
    T_EQ(SFileSetFilePointer(file, 4090, NULL, SEEK_SET), 4090);
    T_ASSERT(SFileReadFile(file, output, 32, &read, NULL));
    T_EQ(read, 32); T_EQ(memcmp(output, input + 4090, read), 0);
    T_EQ(SFileSetFilePointer(file, 8188, NULL, SEEK_SET), 8188);
    T_ASSERT(SFileReadFile(file, output, 32, &read, NULL));
    T_EQ(read, 32); T_EQ(memcmp(output, input + 8188, read), 0);
    T_EQ(SFileSetFilePointer(file, 4000, NULL, SEEK_SET), 4000);
    T_ASSERT(SFileReadFile(file, output, 64, &read, NULL));
    T_EQ(read, 64); T_EQ(memcmp(output, input + 4000, read), 0);
    SFileCloseFile(file);
    T_ASSERT(SFileOpenFileEx(archive, "war3map.j", 0, &file));
    T_ASSERT(SFileReadFile(file, output, 64, &read, NULL));
    T_EQ(read, 64); T_EQ(memcmp(output, input, read), 0);
    SFileCloseFile(file);
    SFileCloseArchive(archive);
    unlink(path);
}

#define W3X_MPQ_OFFSET 0x200 // bytes; the HM3W map header in front of a map's MPQ header, as in Castle Fight v1.14b
#define PM_FILE_SIZE 6000 // bytes; two 4096-byte sectors, so the reader must use the sector shift's low byte

static char const *const pm_names[] = { "war3map.w3i", "Scripts\\war3map.j" };

/* A map our writer made, behind an HM3W header the way World Editor saves one; tests then fill its MPQ header with
 * the junk map protectors write. data[0] compresses into sectors, data[1] is stored. */
static uint8_t *ProtectedMap(uint8_t data[2][PM_FILE_SIZE], uint32_t *size)
{
    char path[MPQ_TEMP_PATH_SIZE];
    uint32_t random = 0x9e3779b9;
    uint8_t *map = NULL;
    handle_t archive;
    FILE *fp;
    long len;
    int fd = MpqTempFile(path, "mpq-protected-XXXXXX");

    T_ASSERT(fd >= 0);
    close(fd);
    for (uint32_t i = 0; i < PM_FILE_SIZE; i++) {
        random ^= random << 13; random ^= random >> 17; random ^= random << 5;
        data[0][i] = "protected "[i % 10], data[1][i] = (uint8_t)random;
    }
    T_ASSERT(SFileCreateArchive(path, 0, 16, &archive));
    for (int i = 0; i < 2; i++)
        T_ASSERT(SFileAddFileFromBuffer(archive, pm_names[i], data[i], PM_FILE_SIZE));
    T_ASSERT(SFileCloseArchive(archive));
    fp = fopen(path, "rb");
    T_NOT_NULL(fp);
    T_EQ(fseek(fp, 0, SEEK_END), 0);
    len = ftell(fp);
    rewind(fp);
    map = calloc(1, W3X_MPQ_OFFSET + len);
    T_NOT_NULL(map);
    T_EQ(fread(map + W3X_MPQ_OFFSET, len, 1, fp), 1);
    fclose(fp);
    unlink(path);
    memcpy(map, "HM3W", 4);
    *size = W3X_MPQ_OFFSET + (uint32_t)len;
    return map;
}

/* Opens the map from memory (a map sent over LAN) and from a file (the map list), and reads both members back. */
static bool ProtectedMapReads(uint8_t const *map, uint32_t size, uint8_t data[2][PM_FILE_SIZE])
{
    char path[MPQ_TEMP_PATH_SIZE];
    uint8_t got[PM_FILE_SIZE];
    bool ok = true;
    int fd = MpqTempFile(path, "mpq-protected-XXXXXX");

    T_ASSERT(fd >= 0 && write(fd, map, size) == (ssize_t)size);
    close(fd);
    for (int from_file = 0; from_file < 2; from_file++) {
        handle_t archive, file;
        uint32_t read;
        if (!(from_file ? SFileOpenArchive(path, 0, 0, &archive) : SFileOpenArchiveFromMemory(map, size, 0, &archive))) {
            ok = false;
            continue;
        }
        for (int i = 0; i < 2; i++) {
            ok &= SFileOpenFileEx(archive, pm_names[i], 0, &file);
            if (!ok)
                break;
            ok &= SFileReadFile(file, got, sizeof(got), &read, NULL) && read == PM_FILE_SIZE && !memcmp(got, data[i], read);
            SFileCloseFile(file);
        }
        SFileCloseArchive(archive);
    }
    unlink(path);
    return ok;
}

/* Map protectors fill the MPQ header fields Warcraft III's Storm ignores or reads only in part with junk, and the maps
 * still play there. These are Castle Fight v1.14b's words (epicwar.com map 106495, MPQ header at 0x200): header size
 * 0x504f7856, an archive size short of the real one, sector shift 0xff0c, and 60,000 blocks in an 843,908-byte file.
 * Storm reads the shift's low byte and as much of each table as the file holds (StormLib documents both). */
TEST(mpq_compression, protected_map_header_junk) {
    uint8_t data[2][PM_FILE_SIZE];
    uint32_t size, *hdr, saved[8];
    uint8_t *map = ProtectedMap(data, &size);

    hdr = (uint32_t *)(map + W3X_MPQ_OFFSET);
    memcpy(saved, hdr, sizeof(saved));
    T_EQ(hdr[3], 3u << 16); /* format 0, shift 3: 4096-byte sectors */
    T_ASSERT(ProtectedMapReads(map, size, data));
    hdr[1] = 0x504f7856;
    hdr[2] = size - W3X_MPQ_OFFSET - 5469;
    hdr[3] |= 0xff00u << 16;
    hdr[7] = 60000;
    T_ASSERT(W3X_MPQ_OFFSET + hdr[5] + 60000 * 16 > size); /* the block table runs past the end of the file */
    T_ASSERT(ProtectedMapReads(map, size, data));
    /* Storm reads the low byte only; a low byte past its 16 MiB sector limit is still refused. */
    hdr[3] = 0xff10u << 16;
    T_ASSERT(!ProtectedMapReads(map, size, data));
    /* A table that starts past the end of the file is not one Storm can read: the header is fake. */
    memcpy(hdr, saved, sizeof(saved));
    hdr[4] = size;
    T_ASSERT(!ProtectedMapReads(map, size, data));
    memcpy(hdr, saved, sizeof(saved));
    hdr[5] = size;
    T_ASSERT(!ProtectedMapReads(map, size, data));
    free(map);
}

/* Whether the map's strong signature verifies for `name`, opened from memory (a map sent over LAN) and from a file
 * (the map list); the two must agree. */
static bool StrongSigned(uint8_t const *map, uint32_t size, char const *name)
{
    char path[MPQ_TEMP_PATH_SIZE];
    handle_t archive;
    bool from_memory, from_file;
    int fd = MpqTempFile(path, "mpq-signed-XXXXXX");

    T_ASSERT(fd >= 0 && write(fd, map, size) == (ssize_t)size);
    close(fd);
    T_ASSERT(SFileOpenArchiveFromMemory(map, size, 0, &archive));
    from_memory = SFileVerifyStrongSignature(archive, name);
    SFileCloseArchive(archive);
    T_ASSERT(SFileOpenArchive(path, 0, 0, &archive));
    from_file = SFileVerifyStrongSignature(archive, name);
    SFileCloseArchive(archive);
    unlink(path);
    T_EQ(from_memory, from_file);
    return from_memory;
}

/* FIPS 180-4's SHA-1 answers: the empty message, "abc", the two-block message and a million 'a's. */
TEST(mpq_compression, sha1_known_answers) {
    static struct { char const *text; uint32_t repeat; char const *digest; } const cases[] = {
        { "", 1, "da39a3ee5e6b4b0d3255bfef95601890afd80709" },
        { "abc", 1, "a9993e364706816aba3e25717850c26c9cd0d89d" },
        { "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 1, "84983e441c3bd26ebaae4aa1f95129e5e54670f1" },
        { "a", 1000000, "34aa973cd4c4daa4f61eeb2bdbad27316534016f" },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        size_t const len = strlen(cases[i].text) * cases[i].repeat;
        uint8_t *msg = malloc(len + 1), digest[20];
        char hex[41];
        FOR_LOOP(j, cases[i].repeat) memcpy(msg + j * strlen(cases[i].text), cases[i].text, strlen(cases[i].text));
        Mpq_TestSha1(msg, len, digest);
        FOR_LOOP(j, 20) snprintf(hex + 2 * j, 3, "%02x", digest[j]);
        T_STREQ(hex, cases[i].digest);
        free(msg);
    }
}

/* Retail shows the Blizzard seal only for a map whose strong signature ('NGIS' and a 2048-bit RSA block after the
 * archive) verifies: SHA-1 over the map from its HM3W header and its upper-case file name, signed with Blizzard's
 * War3 map key. Here a test key stands in for Blizzard's. A changed byte anywhere, the header included, another
 * file name, a footer of noise (only 'NGIS' right) or no footer at all show no seal. */
TEST(mpq_compression, strong_signature_verifies) {
    uint8_t data[2][PM_FILE_SIZE];
    uint32_t size;
    uint8_t *map = ProtectedMap(data, &size), *signed_map = calloc(1, size + 260);
    char const *name = "Maps\\Download\\(2)Signed.w3m";

    T_NOT_NULL(signed_map);
    memcpy(signed_map, map, size);
    Mpq_TestSetStrongKey(mpq_test_key_n, mpq_test_key_d);
    T_ASSERT(!StrongSigned(map, size, name));
    T_ASSERT(Mpq_TestSignStrong(signed_map, size + 260, name));
    T_ASSERT(StrongSigned(signed_map, size + 260, name));
    T_ASSERT(StrongSigned(signed_map, size + 260, "(2)signed.W3M")); /* the plain name, in upper case */
    T_ASSERT(ProtectedMapReads(signed_map, size + 260, data)); /* the footer is no part of the archive */
    T_ASSERT(!StrongSigned(signed_map, size + 260, "Maps\\(2)Signed (1).w3m"));
    FOR_LOOP(i, 3) {
        uint32_t const at = (uint32_t[]){ 8, W3X_MPQ_OFFSET + 100, size + 100 }[i]; /* map header, archive, signature */
        signed_map[at] ^= 1;
        T_ASSERT(!StrongSigned(signed_map, size + 260, name));
        signed_map[at] ^= 1;
    }
    T_ASSERT(!StrongSigned(signed_map, size + 260 - 1, name)); /* the footer must be the file's last 260 bytes */
    Mpq_TestSetStrongKey(NULL, NULL);
    T_ASSERT(!StrongSigned(signed_map, size + 260, name)); /* Blizzard's key does not take the test key's signature */
    memset(signed_map + size + 4, 0x5a, 256);
    T_ASSERT(!StrongSigned(signed_map, size + 260, name)); /* a forged footer: 'NGIS' and noise */
    free(signed_map);
    free(map);
}

/* Lays out the map's hash table anew: the given 16-byte entries, each in the first free slot from its name's start in
 * a table of `count` slots (Storm's probe order), every other slot `fill`. */
static void PlaceHashEntries(uint8_t *map, uint32_t count, uint32_t fill, uint32_t const (*entries)[5], int n)
{
    uint32_t *hdr = (uint32_t *)(map + W3X_MPQ_OFFSET), *hashes = (uint32_t *)(map + W3X_MPQ_OFFSET + hdr[4]);
    uint32_t held = MIN(count, hdr[6]);

    for (uint32_t i = 0; i < held * 4; i++)
        hashes[i] = i % 4 == 3 ? fill : 0xffffffff;
    for (int i = 0; i < n; i++) {
        uint32_t slot = entries[i][0] & (count - 1);
        while (slot >= held || hashes[slot * 4 + 3] != fill || hashes[slot * 4] != 0xffffffff)
            slot = (slot + 1) & (count - 1);
        memcpy(hashes + slot * 4, entries[i] + 1, 16);
    }
    Mpq_TestEncryptBlock((uint8_t *)hashes, held * 16, 0xc3af3770);
}

/* One entry for PlaceHashEntries: the name's start hash, its two name hashes, locale, platform and block. */
#define PM_ENTRY(name, locale, platform, block) \
    { Mpq_TestHashString(name, 0), Mpq_TestHashString(name, 1), Mpq_TestHashString(name, 2), \
      (uint32_t)(locale) | (uint32_t)(platform) << 16, (block) }

/* Castle Fight v1.14b hides each file among decoys with the same name hashes: one with platform 30 and one with a junk
 * locale before the real entry, one with a junk locale after it, all pointing at garbage blocks, and every block's
 * compressed size is 5. Storm probes from the name's start hash to a free slot and takes the last neutral entry, and
 * never reads the compressed size of a file split into sectors. */
TEST(mpq_compression, protected_map_decoy_entries) {
    uint8_t data[2][PM_FILE_SIZE];
    uint32_t size, *hdr, *blocks;
    uint8_t *map = ProtectedMap(data, &size);
    uint32_t const entries[][5] = {
        PM_ENTRY(pm_names[0], 0, 30, 2), PM_ENTRY(pm_names[0], 0x122d, 0, 1), PM_ENTRY(pm_names[0], 0, 0, 0),
        PM_ENTRY(pm_names[0], 0x3116, 0, 2), PM_ENTRY(pm_names[0], 0, 0, 60000),
        PM_ENTRY(pm_names[1], 0, 30, 0), PM_ENTRY(pm_names[1], 0x23f7, 0, 0), PM_ENTRY(pm_names[1], 0, 0, 1),
        PM_ENTRY(pm_names[1], 0x36b8, 0, 0),
    };

    hdr = (uint32_t *)(map + W3X_MPQ_OFFSET);
    blocks = (uint32_t *)(map + W3X_MPQ_OFFSET + hdr[5]);
    Mpq_TestDecryptBlock((uint8_t *)blocks, hdr[7] * 16, 0xec83b3a3);
    T_EQ(blocks[3], 0x80000200u); /* data[0] is split into compressed sectors */
    blocks[1] = 5;
    Mpq_TestEncryptBlock((uint8_t *)blocks, hdr[7] * 16, 0xec83b3a3);
    PlaceHashEntries(map, hdr[6], 0xffffffff, entries, sizeof(entries) / sizeof(entries[0]));
    T_ASSERT(ProtectedMapReads(map, size, data));
    free(map);
}

/* Storm's probe ends at a free slot: an entry past one is not the file's, though this reader used to scan the whole
 * table for it. */
TEST(mpq_compression, hash_probe_stops_at_free_slot) {
    uint8_t data[2][PM_FILE_SIZE];
    uint32_t size, *hdr, *hashes, start;
    uint8_t *map = ProtectedMap(data, &size);
    uint32_t const entries[][5] = { PM_ENTRY(pm_names[0], 0, 0, 0), PM_ENTRY(pm_names[1], 0, 0, 1) };
    handle_t archive, file;

    hdr = (uint32_t *)(map + W3X_MPQ_OFFSET);
    PlaceHashEntries(map, hdr[6], 0xffffffff, entries, 2);
    T_ASSERT(ProtectedMapReads(map, size, data));
    /* Move the second file's entry one slot past the free slot that follows its start. */
    hashes = (uint32_t *)(map + W3X_MPQ_OFFSET + hdr[4]);
    Mpq_TestDecryptBlock((uint8_t *)hashes, hdr[6] * 16, 0xc3af3770);
    start = entries[1][0] & (hdr[6] - 1);
    while (hashes[start * 4 + 3] != 1)
        start = (start + 1) & (hdr[6] - 1);
    memcpy(hashes + ((start + 2) & (hdr[6] - 1)) * 4, hashes + start * 4, 16);
    T_EQ(hashes[((start + 1) & (hdr[6] - 1)) * 4 + 3], 0xffffffffu);
    memset(hashes + start * 4, 0xff, 16);
    Mpq_TestEncryptBlock((uint8_t *)hashes, hdr[6] * 16, 0xc3af3770);
    T_ASSERT(SFileOpenArchiveFromMemory(map, size, 0, &archive));
    T_ASSERT(SFileOpenFileEx(archive, pm_names[0], 0, &file));
    SFileCloseFile(file);
    T_ASSERT(!SFileOpenFileEx(archive, pm_names[1], 0, &file));
    SFileCloseArchive(archive);
    free(map);
}

/* Spazzler-protected maps declare 0x100000 hash slots, far more than the file holds. Storm reads the slots the file
 * holds and zero-fills the rest, which match no name and do not end a probe: a lookup that starts past the end of
 * the file wraps around to the real entries at the start of the table. */
TEST(mpq_compression, protected_map_hash_table_past_end_of_file) {
    uint8_t data[2][PM_FILE_SIZE];
    uint32_t size, *hdr;
    uint8_t *map = ProtectedMap(data, &size);
    uint32_t entries[][5] = { PM_ENTRY(pm_names[0], 0, 0, 0), PM_ENTRY(pm_names[1], 0, 0, 1) };

    hdr = (uint32_t *)(map + W3X_MPQ_OFFSET);
    for (int i = 0; i < 2; i++)
        entries[i][0] = 0; /* the protector put the real entries in the first slots */
    PlaceHashEntries(map, hdr[6], 0xfffffffe, entries, 2);
    hdr[6] = 0x100000;
    T_ASSERT(W3X_MPQ_OFFSET + hdr[4] + 0x100000 * 16 > size);
    T_ASSERT(ProtectedMapReads(map, size, data));
    free(map);
}

/* Mark Adler's blast.c reference stream, wrapped in the MPQ method byte. */
static uint8_t const pkware_sector[] = { 0x08, 0x00, 0x04, 0x82, 0x24, 0x25, 0x8f, 0x80, 0x7f };

TEST(mpq_compression, pkware_sector) {
    uint8_t out[14] = {0};
    uint32_t size = 0;
    T_ASSERT(Mpq_TestDecompressSector(pkware_sector, sizeof(pkware_sector), out, 13, &size));
    T_EQ(size, 13);
    T_STREQ((char *)out, "AIAIAIAIAIAIA");
}

TEST(mpq_compression, pkware_rejects_short_input_and_output_overflow) {
    uint8_t out[14] = {0};
    uint32_t size = 0;
    out[12] = 0x55;
    T_ASSERT(!Mpq_TestDecompressSector(pkware_sector, sizeof(pkware_sector), out, 12, &size));
    T_EQ(out[12], 0x55);
    T_ASSERT(!Mpq_TestDecompressSector(pkware_sector, 5, out, sizeof(out), &size));
}
