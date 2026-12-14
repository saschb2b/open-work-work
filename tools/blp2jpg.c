#include "tool_common.h"

#include <ctype.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

#ifdef _WIN32
#include <direct.h>
#define mkdir_one(path) _mkdir(path)
#else
#define mkdir_one(path) mkdir(path, 0775)
#endif

/* Standalone like imgdiff (its own Makefile rule): the renderer library defines stb_image too. The band order is the
 * engine's for BLP1 JPEG (renderer/r_blp1.c), so a picture shows what the game draws. */
#define STB_IMAGE_IMPLEMENTATION
#define STBI_WARCRAFT3_BLP_JPEG_RGBA_BANDS
#include "renderer/stb/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "renderer/stb/stb_image_write.h"

#define BLP1_MAGIC 0x31504c42u
#define BLP2_MAGIC 0x32504c42u

typedef struct {
    uint8_t r, g, b, a;
} rgba8_t;

typedef struct {
    uint32_t magic;
    uint32_t type;
    uint32_t alpha_bits;
    uint32_t width;
    uint32_t height;
    uint32_t extra;
    uint32_t has_mipmaps;
    uint32_t offsets[16];
    uint32_t lengths[16];
} blp1_header_t;

typedef struct {
    uint32_t magic;
    uint32_t type;
    uint8_t encoding;
    uint8_t alpha_depth;
    uint8_t alpha_encoding;
    uint8_t has_mipmaps;
    uint32_t width;
    uint32_t height;
    uint32_t offsets[16];
    uint32_t lengths[16];
    uint32_t palette[256];
} blp2_header_t;

typedef struct {
    uint32_t width;
    uint32_t height;
    rgba8_t *pixels;
} image_t;

static void usage(void) {
    fprintf(stderr,
            "Usage:\n"
            "  blp2jpg [-mpq <archive.mpq> ...] [-outdir <dir>] [-scale <n>] <file.blp> [...]\n"
            "  blp2jpg [-mpq <archive.mpq> ...] [-scale <n>] -o <out.png|out.jpg> <file.blp|file.tga>\n"
            "\n"
            "Writes JPEGs beside local BLP files. For MPQ archive paths, mirrors the archive\n"
            "path under -outdir, or under the current directory when -outdir is omitted.\n"
            "-o writes one picture to that path: PNG keeps the alpha, JPEG lays it over a checkerboard.\n"
            "Reads BLP1 (JPEG and paletted), BLP2 and what stb_image reads (TGA, PNG, ...).\n"
            "\n"
            "Examples:\n"
            "  blp2jpg UI/Widgets/Glues/GlueScreen-Button1-Border.blp\n"
            "  blp2jpg -mpq War3.mpq -outdir build/blp-preview UI/Widgets/Glues/GlueScreen-Button1-Border.blp\n");
}

static uint32_t read_u32(uint8_t const *p) {
    return ((uint32_t)p[0]) |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static rgba8_t palette_bgra_to_rgba(uint8_t const *palette, uint8_t index) {
    uint8_t const *p = palette + index * 4;
    return (rgba8_t) { p[2], p[1], p[0], p[3] };
}

static uint8_t blp_alpha_at(uint8_t const *alpha, uint32_t i, uint32_t alpha_bits) {
    switch (alpha_bits) {
        case 0:
            return 255;
        case 1:
            return (alpha[i >> 3] & (1u << (i & 7))) ? 255 : 0;
        case 4: {
            uint8_t byte = alpha[i >> 1];
            uint8_t nibble = (i & 1) ? (byte >> 4) : (byte & 0x0f);
            return (uint8_t)((nibble << 4) | nibble);
        }
        case 8:
            return alpha[i];
        default:
            return 255;
    }
}

static rgba8_t dxt_color_565_to_rgba(uint16_t color, uint8_t alpha) {
    uint8_t r = (uint8_t)(((color >> 11) & 0x1f) * 255 / 31);
    uint8_t g = (uint8_t)(((color >> 5) & 0x3f) * 255 / 63);
    uint8_t b = (uint8_t)((color & 0x1f) * 255 / 31);
    return (rgba8_t) { r, g, b, alpha };
}

static void dxt_decode_color_block(uint8_t const *block, rgba8_t colors[4], bool four_color) {
    uint16_t c0 = (uint16_t)(block[0] | (block[1] << 8));
    uint16_t c1 = (uint16_t)(block[2] | (block[3] << 8));

    colors[0] = dxt_color_565_to_rgba(c0, 255);
    colors[1] = dxt_color_565_to_rgba(c1, 255);

    if (four_color || c0 > c1) {
        colors[2] = (rgba8_t){
            (uint8_t)((2 * colors[0].r + colors[1].r) / 3),
            (uint8_t)((2 * colors[0].g + colors[1].g) / 3),
            (uint8_t)((2 * colors[0].b + colors[1].b) / 3),
            255
        };
        colors[3] = (rgba8_t){
            (uint8_t)((colors[0].r + 2 * colors[1].r) / 3),
            (uint8_t)((colors[0].g + 2 * colors[1].g) / 3),
            (uint8_t)((colors[0].b + 2 * colors[1].b) / 3),
            255
        };
    } else {
        colors[2] = (rgba8_t){
            (uint8_t)((colors[0].r + colors[1].r) / 2),
            (uint8_t)((colors[0].g + colors[1].g) / 2),
            (uint8_t)((colors[0].b + colors[1].b) / 2),
            255
        };
        colors[3] = (rgba8_t){ 0, 0, 0, 0 };
    }
}

static void dxt_decode_alpha_dxt3(uint8_t const *block, uint8_t alpha[16]) {
    for (uint32_t i = 0; i < 16; i++) {
        uint8_t value = (uint8_t)((block[i / 2] >> ((i & 1) * 4)) & 0x0f);
        alpha[i] = (uint8_t)((value << 4) | value);
    }
}

static void dxt_decode_alpha_dxt5(uint8_t const *block, uint8_t alpha[16]) {
    uint8_t table[8];
    uint64_t bits = 0;

    table[0] = block[0];
    table[1] = block[1];
    if (table[0] > table[1]) {
        table[2] = (uint8_t)((6 * table[0] + 1 * table[1]) / 7);
        table[3] = (uint8_t)((5 * table[0] + 2 * table[1]) / 7);
        table[4] = (uint8_t)((4 * table[0] + 3 * table[1]) / 7);
        table[5] = (uint8_t)((3 * table[0] + 4 * table[1]) / 7);
        table[6] = (uint8_t)((2 * table[0] + 5 * table[1]) / 7);
        table[7] = (uint8_t)((1 * table[0] + 6 * table[1]) / 7);
    } else {
        table[2] = (uint8_t)((4 * table[0] + 1 * table[1]) / 5);
        table[3] = (uint8_t)((3 * table[0] + 2 * table[1]) / 5);
        table[4] = (uint8_t)((2 * table[0] + 3 * table[1]) / 5);
        table[5] = (uint8_t)((1 * table[0] + 4 * table[1]) / 5);
        table[6] = 0;
        table[7] = 255;
    }

    for (uint32_t i = 0; i < 6; i++) {
        bits |= ((uint64_t)block[2 + i]) << (8 * i);
    }
    for (uint32_t i = 0; i < 16; i++) {
        alpha[i] = table[(bits >> (3 * i)) & 7u];
    }
}

static bool decode_blp2_dxt(blp2_header_t const *header, uint8_t const *payload, image_t *out) {
    uint32_t blocks_x;
    uint32_t blocks_y;
    uint8_t const *src = payload;
    uint8_t const *src_end = payload + header->lengths[0];

    blocks_x = (header->width + 3) / 4;
    blocks_y = (header->height + 3) / 4;

    for (uint32_t by = 0; by < blocks_y; by++) {
        for (uint32_t bx = 0; bx < blocks_x; bx++) {
            uint8_t alpha[16];
            rgba8_t colors[4];
            uint8_t const *color_block;
            uint32_t indices;
            uint32_t block_size;

            memset(alpha, 255, sizeof(alpha));
            if (header->alpha_encoding == 1) {
                block_size = 16;
                if ((size_t)(src_end - src) < block_size) {
                    fprintf(stderr, "BLP2 DXT3 block truncated\n");
                    return false;
                }
                dxt_decode_alpha_dxt3(src, alpha);
                color_block = src + 8;
            } else if (header->alpha_encoding == 7) {
                block_size = 16;
                if ((size_t)(src_end - src) < block_size) {
                    fprintf(stderr, "BLP2 DXT5 block truncated\n");
                    return false;
                }
                dxt_decode_alpha_dxt5(src, alpha);
                color_block = src + 8;
            } else {
                block_size = 8;
                if ((size_t)(src_end - src) < block_size) {
                    fprintf(stderr, "BLP2 DXT1 block truncated\n");
                    return false;
                }
                color_block = src;
            }
            src += block_size;

            dxt_decode_color_block(color_block, colors, header->alpha_encoding != 0);
            indices = (uint32_t)(color_block[4] |
                                 (color_block[5] << 8) |
                                 (color_block[6] << 16) |
                                 (color_block[7] << 24));

            for (uint32_t py = 0; py < 4; py++) {
                for (uint32_t px = 0; px < 4; px++) {
                    uint32_t i = py * 4 + px;
                    uint32_t x = bx * 4 + px;
                    uint32_t y = by * 4 + py;
                    rgba8_t color;
                    if (x >= header->width || y >= header->height) {
                        continue;
                    }
                    color = colors[(indices >> (2 * i)) & 3u];
                    color.a = alpha[i];
                    out->pixels[y * header->width + x] = color;
                }
            }
        }
    }
    return true;
}

/* A BLP1 JPEG keeps one JPEG header for every mip, then each mip's scan data: joined they are one JPEG. This tool used
 * to refuse them (a quarter of its uses on retail art, the skies among them). */
static bool decode_blp1_jpeg(uint8_t const *data, size_t size, blp1_header_t const *header, image_t *out) {
    size_t const head = sizeof(*header) + 4;
    uint32_t hsize;
    uint8_t *jpeg, *rgba;
    int w, h;

    if (size < head || (hsize = read_u32(data + sizeof(*header))) > size - head) {
        fprintf(stderr, "BLP1 JPEG header outside file\n");
        return false;
    }
    if (header->offsets[0] >= size || header->lengths[0] > size - header->offsets[0]) {
        fprintf(stderr, "BLP1 mip 0 outside file\n");
        return false;
    }
    jpeg = Tool_XMalloc(hsize + header->lengths[0]);
    memcpy(jpeg, data + head, hsize);
    memcpy(jpeg + hsize, data + header->offsets[0], header->lengths[0]);
    rgba = stbi_load_from_memory(jpeg, (int)(hsize + header->lengths[0]), &w, &h, NULL, 4);
    free(jpeg);
    if (!rgba) {
        fprintf(stderr, "BLP1 JPEG: %s\n", stbi_failure_reason());
        return false;
    }
    out->width = (uint32_t)w;
    out->height = (uint32_t)h;
    out->pixels = Tool_XMalloc(sizeof(*out->pixels) * (size_t)w * (size_t)h);
    memcpy(out->pixels, rgba, sizeof(*out->pixels) * (size_t)w * (size_t)h);
    stbi_image_free(rgba);
    return true;
}

static bool decode_blp1(uint8_t const *data, size_t size, image_t *out) {
    blp1_header_t header;
    uint8_t const *palette;
    uint8_t const *indices;
    uint8_t const *alpha;
    uint32_t count;

    if (size < sizeof(header)) {
        fprintf(stderr, "BLP1 too small\n");
        return false;
    }
    memcpy(&header, data, sizeof(header));
    if (header.width == 0 || header.height == 0 || header.width > 16384 || header.height > 16384) {
        fprintf(stderr, "Invalid BLP1 dimensions %ux%u\n", header.width, header.height);
        return false;
    }
    if (header.type == 0)
        return decode_blp1_jpeg(data, size, &header, out);
    if (size < sizeof(header) + 1024) {
        fprintf(stderr, "BLP1 missing palette\n");
        return false;
    }
    if (header.offsets[0] >= size || header.lengths[0] > size - header.offsets[0]) {
        fprintf(stderr, "BLP1 mip 0 outside file\n");
        return false;
    }

    count = header.width * header.height;
    if (header.lengths[0] < count) {
        fprintf(stderr, "BLP1 mip 0 too small\n");
        return false;
    }
    palette = data + sizeof(header);
    indices = data + header.offsets[0];
    alpha = indices + count;

    out->width = header.width;
    out->height = header.height;
    out->pixels = Tool_XMalloc(sizeof(*out->pixels) * count);
    for (uint32_t i = 0; i < count; i++) {
        out->pixels[i] = palette_bgra_to_rgba(palette, indices[i]);
        out->pixels[i].a = blp_alpha_at(alpha, i, header.alpha_bits);
    }
    return true;
}

static bool decode_blp2(uint8_t const *data, size_t size, image_t *out) {
    blp2_header_t header;
    uint32_t count;
    uint8_t const *payload;

    if (size < sizeof(header)) {
        fprintf(stderr, "BLP2 too small\n");
        return false;
    }
    memcpy(&header, data, sizeof(header));
    if (header.width == 0 || header.height == 0 || header.width > 16384 || header.height > 16384) {
        fprintf(stderr, "Invalid BLP2 dimensions %ux%u\n", header.width, header.height);
        return false;
    }
    if (header.offsets[0] >= size || header.lengths[0] > size - header.offsets[0]) {
        fprintf(stderr, "BLP2 mip 0 outside file\n");
        return false;
    }

    count = header.width * header.height;
    payload = data + header.offsets[0];
    out->width = header.width;
    out->height = header.height;
    out->pixels = Tool_XMalloc(sizeof(*out->pixels) * count);

    if (header.encoding == 1) {
        uint8_t const *indices = payload;
        uint8_t const *alpha = payload + count;
        uint8_t const *palette = (uint8_t const *)header.palette;
        if (header.lengths[0] < count) {
            fprintf(stderr, "BLP2 paletted mip 0 too small\n");
            free(out->pixels);
            out->pixels = NULL;
            return false;
        }
        for (uint32_t i = 0; i < count; i++) {
            out->pixels[i] = palette_bgra_to_rgba(palette, indices[i]);
            out->pixels[i].a = blp_alpha_at(alpha, i, header.alpha_depth);
        }
        return true;
    }

    if (header.encoding == 3) {
        if (header.lengths[0] < count * 4u) {
            fprintf(stderr, "BLP2 BGRA mip 0 too small\n");
            free(out->pixels);
            out->pixels = NULL;
            return false;
        }
        for (uint32_t i = 0; i < count; i++) {
            uint8_t const *p = payload + i * 4;
            out->pixels[i] = (rgba8_t) { p[2], p[1], p[0], p[3] };
        }
        return true;
    }

    if (header.encoding == 2) {
        bool ok;
        ok = decode_blp2_dxt(&header, payload, out);
        if (!ok) {
            free(out->pixels);
            out->pixels = NULL;
        }
        return ok;
    }

    fprintf(stderr, "Unsupported BLP2 encoding %u\n", header.encoding);
    free(out->pixels);
    out->pixels = NULL;
    return false;
}

/* A BLP by its magic, else what stb_image reads (a TGA has no magic of its own). */
static bool decode_blp(uint8_t const *data, size_t size, image_t *out) {
    uint32_t magic;
    uint8_t *rgba;
    int w, h;

    memset(out, 0, sizeof(*out));
    if (size < 4) {
        fprintf(stderr, "File too small\n");
        return false;
    }
    magic = read_u32(data);
    if (magic == BLP1_MAGIC) {
        return decode_blp1(data, size, out);
    }
    if (magic == BLP2_MAGIC) {
        return decode_blp2(data, size, out);
    }
    if (size > (size_t)INT32_MAX || !(rgba = stbi_load_from_memory(data, (int)size, &w, &h, NULL, 4))) {
        fprintf(stderr, "Not a BLP or an image stb_image reads: %s\n", stbi_failure_reason());
        return false;
    }
    out->width = (uint32_t)w;
    out->height = (uint32_t)h;
    out->pixels = Tool_XMalloc(sizeof(*out->pixels) * (size_t)w * (size_t)h);
    memcpy(out->pixels, rgba, sizeof(*out->pixels) * (size_t)w * (size_t)h);
    stbi_image_free(rgba);
    return true;
}

static bool mkdir_p(char const *path) {
    char *copy;
    char *p;

    if (!path || !*path) {
        return true;
    }
    copy = Tool_XStrdup(path);
    Tool_NormalizeSlashes(copy, '/');
    for (p = copy + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir_one(copy) != 0 && errno != EEXIST) {
                fprintf(stderr, "mkdir %s: %s\n", copy, strerror(errno));
                free(copy);
                return false;
            }
            *p = '/';
        }
    }
    if (mkdir_one(copy) != 0 && errno != EEXIST) {
        fprintf(stderr, "mkdir %s: %s\n", copy, strerror(errno));
        free(copy);
        return false;
    }
    free(copy);
    return true;
}

/* Where a picture goes: `out` as given (-o), else the input's path (under outdir, mirrored for an archive path) with
 * .jpg for its extension. The parent folders are made. */
static char *output_path_for(char const *input, char const *outdir, char const *out, bool from_mpq) {
    char *path;
    char *parent;
    char *dot;

    if (out) {
        path = Tool_XStrdup(out);
    } else {
        path = from_mpq || outdir ? Tool_PathJoin(outdir ? outdir : "", input) : Tool_XStrdup(input);
        Tool_NormalizeSlashes(path, '/');
        dot = strrchr(path, '.');
        size_t base_len = dot ? (size_t)(dot - path) : strlen(path);
        path = Tool_XRealloc(path, base_len + 5);
        memcpy(path + base_len, ".jpg", 5);
    }

    parent = Tool_PathParent(path);
    if (!mkdir_p(parent)) {
        free(parent);
        free(path);
        return NULL;
    }
    free(parent);
    return path;
}

static rgba8_t checker_color(uint32_t x, uint32_t y) {
    uint8_t v = (((x / 8) + (y / 8)) & 1) ? 72 : 32;
    return (rgba8_t) { v, v, v, 255 };
}

static uint8_t blend_channel(uint8_t fg, uint8_t bg, uint8_t a) {
    return (uint8_t)(((uint32_t)fg * a + (uint32_t)bg * (255 - a) + 127) / 255);
}

/* The picture scaled by whole pixels; a JPEG has no alpha, so `flatten` lays the pixels over a checkerboard. */
static rgba8_t *scale_pixels(image_t const *image, int scale, bool flatten) {
    uint32_t out_w = image->width * (uint32_t)scale;
    uint32_t out_h = image->height * (uint32_t)scale;
    rgba8_t *out = Tool_XMalloc(sizeof(*out) * out_w * out_h);

    for (uint32_t y = 0; y < out_h; y++) {
        for (uint32_t x = 0; x < out_w; x++) {
            rgba8_t src = image->pixels[(y / (uint32_t)scale) * image->width + (x / (uint32_t)scale)];
            rgba8_t bg = checker_color(x, y);
            out[y * out_w + x] = flatten ? (rgba8_t){ blend_channel(src.r, bg.r, src.a), blend_channel(src.g, bg.g, src.a),
                                                      blend_channel(src.b, bg.b, src.a), 255 } : src;
        }
    }
    return out;
}

/* PNG when the path ends in .png (alpha kept), else JPEG. This used to write JPEG through macOS ImageIO only and fail
 * everywhere else. */
static bool write_picture(char const *path, image_t const *image, int scale) {
    bool png = !strcasecmp(Tool_PathExt(path), "png");
    int w = (int)(image->width * (uint32_t)scale), h = (int)(image->height * (uint32_t)scale);
    rgba8_t *px = scale_pixels(image, scale, !png);
    bool ok = png ? stbi_write_png(path, w, h, 4, px, w * 4) : stbi_write_jpg(path, w, h, 4, px, 95);

    free(px);
    if (!ok)
        fprintf(stderr, "Failed to write %s\n", path);
    return ok;
}

static uint8_t *read_local_file(char const *path, size_t *out_size) {
    FILE *f = fopen(path, "rb");
    uint8_t *data;
    long len;

    if (!f) {
        fprintf(stderr, "%s: %s\n", path, strerror(errno));
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) != 0 || (len = ftell(f)) < 0 || fseek(f, 0, SEEK_SET) != 0) {
        fprintf(stderr, "%s: failed to determine size\n", path);
        fclose(f);
        return NULL;
    }
    data = Tool_XMalloc((size_t)len);
    if (fread(data, 1, (size_t)len, f) != (size_t)len) {
        fprintf(stderr, "%s: failed to read\n", path);
        free(data);
        fclose(f);
        return NULL;
    }
    fclose(f);
    *out_size = (size_t)len;
    return data;
}

static uint8_t *read_mpq_file(handle_t const *archives, size_t archive_count, char const *path, size_t *out_size) {
    handle_t file = Tool_OpenFile(archives, archive_count, path);
    uint32_t size;
    uint8_t *data;

    if (!file) {
        fprintf(stderr, "%s: not found in MPQ archives\n", path);
        return NULL;
    }
    size = SFileGetFileSize(file, NULL);
    data = Tool_XMalloc(size);
    if (!SFileReadFile(file, data, size, NULL, NULL)) {
        fprintf(stderr, "%s: failed to read from MPQ\n", path);
        free(data);
        Tool_CloseFile(file);
        return NULL;
    }
    Tool_CloseFile(file);
    *out_size = size;
    return data;
}

static bool convert_one(handle_t const *archives,
                        size_t archive_count,
                        char const *path,
                        char const *outdir,
                        char const *out,
                        int scale,
                        bool from_mpq) {
    size_t size = 0;
    uint8_t *data = from_mpq ? read_mpq_file(archives, archive_count, path, &size) : read_local_file(path, &size);
    image_t image;
    char *out_path;
    bool ok;

    if (!data) {
        return false;
    }
    ok = decode_blp(data, size, &image);
    free(data);
    if (!ok) {
        return false;
    }

    out_path = output_path_for(path, outdir, out, from_mpq);
    if (!out_path) {
        free(image.pixels);
        return false;
    }
    ok = write_picture(out_path, &image, scale);
    if (ok) {
        printf("%s -> %s (%ux%u, scale %d)\n", path, out_path, image.width, image.height, scale);
    }
    free(out_path);
    free(image.pixels);
    return ok;
}

int main(int argc, char **argv) {
    handle_t archives[64] = { 0 };
    size_t archive_count = sizeof(archives) / sizeof(*archives);
    char const *outdir = NULL;
    char const *out = NULL;
    int scale = 1;
    int first_file = 1;
    bool have_mpq = false;
    bool ok = true;

    if (argc < 2) {
        usage();
        return 1;
    }

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-mpq") || !strcmp(argv[i], "--mpq")) {
            if (++i >= argc) {
                usage();
                return 1;
            }
            if (!Tool_AddArchive(archives, archive_count, argv[i])) {
                return 1;
            }
            have_mpq = true;
            first_file = i + 1;
        } else if (!strcmp(argv[i], "-outdir") || !strcmp(argv[i], "--outdir")) {
            if (++i >= argc) {
                usage();
                return 1;
            }
            outdir = argv[i];
            first_file = i + 1;
        } else if (!strcmp(argv[i], "-o")) {
            if (++i >= argc) {
                usage();
                return 1;
            }
            out = argv[i];
            first_file = i + 1;
        } else if (!strcmp(argv[i], "-scale") || !strcmp(argv[i], "--scale")) {
            if (++i >= argc) {
                usage();
                return 1;
            }
            scale = atoi(argv[i]);
            if (scale < 1 || scale > 32) {
                fprintf(stderr, "scale must be 1..32\n");
                return 1;
            }
            first_file = i + 1;
        } else if (argv[i][0] == '-') {
            usage();
            return 1;
        } else {
            first_file = i;
            break;
        }
    }

    if (first_file >= argc || (out && first_file != argc - 1)) {
        usage();
        Tool_CloseArchives(archives, archive_count);
        return 1;
    }

    for (int i = first_file; i < argc; i++) {
        ok = convert_one(archives, archive_count, argv[i], outdir, out, scale, have_mpq) && ok;
    }

    Tool_CloseArchives(archives, archive_count);
    return ok ? 0 : 1;
}
