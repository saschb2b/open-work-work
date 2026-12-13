/* A sequence of small MPQ sectors should use one underlying browser file read. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/web_archive.h"

int main(void) {
    webArchive_t cache = { 0 };
    unsigned char src[140000], out[70000];
    FILE *fp = tmpfile();
    assert(fp);
    for (size_t i = 0; i < sizeof(src); ++i) src[i] = (unsigned char)(i ^ (i >> 8));
    assert(fwrite(src, 1, sizeof(src), fp) == sizeof(src));
    assert(Web_ReadArchive(&cache, fp, out, 4096) == 4096);
    long first = ftell(fp);
    cache.pos = 4096;
    assert(Web_ReadArchive(&cache, fp, out, 4096) == 4096 && ftell(fp) == first);
    assert(!memcmp(out, src + 4096, 4096));
    cache.pos = 64000;
    assert(Web_ReadArchive(&cache, fp, out, 4096) == 4096 && !memcmp(out, src + 64000, 4096));
    cache.pos = 17;
    assert(Web_ReadArchive(&cache, fp, out, sizeof(out)) == sizeof(out) && !memcmp(out, src + 17, sizeof(out)));
    cache.pos = sizeof(src) - 13;
    assert(Web_ReadArchive(&cache, fp, out, 32) == 13 && !memcmp(out, src + sizeof(src) - 13, 13));
    assert(Web_ReadArchive(&cache, fp, out, 1) == 0);
    fclose(fp);
    return 0;
}
