#include "r_local.h"
#include "r_async.h"
#include "r_blp.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_WARCRAFT3_BLP_JPEG_RGBA_BANDS
#include "stb/stb_image.h"
#undef STBI_WARCRAFT3_BLP_JPEG_RGBA_BANDS
#undef STB_IMAGE_IMPLEMENTATION

// A description of the BLP1 format can be found in the file doc/MagosBformat.txt
struct tBLP1Header
{
    uint32_t    magic;
    uint32_t    type;           // 0: JPEG, 1: palette
    uint32_t    alphaBits;      // 0, 1, 4 or 8 bits
    uint32_t    width;          // In pixels, power-of-two
    uint32_t    height;
    uint32_t    extra;          // Usually 4 or 5, unknown purpose
    uint32_t    hasMipmaps;     // 0 or non-zero
    uint32_t    offsets[16];
    uint32_t    lengths[16];
};


// Additional informations about a BLP1 file
struct tBLP1Infos
{
    uint8_t nbMipLevels;    // The number of mip levels

    union {
        color32_t  palette[256];   // 256 BGRA colors

        struct {
            uint32_t headerSize;
            uint8_t const *header;  // Borrowed from the file until the last mip upload
        } jpeg;
    };
};


// Internal representation of any BLP header
struct tInternalBLPInfos {
    struct tBLP1Header header;
    struct tBLP1Infos  infos;
};

color32_t *blp1_convert_jpeg(uint8_t* pSrc, struct tBLP1Infos* pInfos, uint32_t size);
color32_t *blp1_convert_paletted_no_alpha(uint8_t* pSrc, struct tBLP1Infos* pInfos, uint32_t width, uint32_t height);
color32_t *blp1_convert_paletted_separated_alpha(uint8_t* pSrc, struct tBLP1Infos* pInfos, uint32_t width, uint32_t height);
color32_t *blp1_convert_paletted_alpha1(uint8_t* pSrc, struct tBLP1Infos* pInfos, uint32_t width, uint32_t height);
color32_t *blp1_convert_paletted_alpha4(uint8_t* pSrc, struct tBLP1Infos* pInfos, uint32_t width, uint32_t height);

enum tBLPFormat blp1_format(struct tInternalBLPInfos* pBLPInfos) {
    if (pBLPInfos->header.type == 0)
        return BLP_FORMAT_JPEG;
    switch (pBLPInfos->header.alphaBits) {
        case BLP_ALPHA_DEPTH_8:
            return BLP_FORMAT_PALETTED_ALPHA_8;
        case BLP_ALPHA_DEPTH_4:
            return BLP_FORMAT_PALETTED_ALPHA_4;
        case BLP_ALPHA_DEPTH_1:
            return BLP_FORMAT_PALETTED_ALPHA_1;
        case BLP_ALPHA_DEPTH_0:
        default:
            return BLP_FORMAT_PALETTED_NO_ALPHA;
    }
}


uint32_t blp1_width(struct tInternalBLPInfos* pBLPInfos, uint32_t mipLevel) {
    // Check the mip level
    if (mipLevel >= pBLPInfos->infos.nbMipLevels)
        mipLevel = pBLPInfos->infos.nbMipLevels - 1;
    return (pBLPInfos->header.width >> mipLevel);
}


uint32_t blp1_height(struct tInternalBLPInfos* pBLPInfos, uint32_t mipLevel) {
    // Check the mip level
    if (mipLevel >= pBLPInfos->infos.nbMipLevels)
        mipLevel = pBLPInfos->infos.nbMipLevels - 1;
    return (pBLPInfos->header.height >> mipLevel);
}


uint32_t blp1_nbMipLevels(struct tInternalBLPInfos* pBLPInfos) {
    return pBLPInfos->infos.nbMipLevels;
}

static color32_t *blp1_convert(handle_t buffer, uint32_t filesize, struct tInternalBLPInfos* pBLPInfos,
                               uint32_t mipLevel, bool force_opaque_jpeg_alpha) {
    // Check the mip level
    if (mipLevel >= pBLPInfos->infos.nbMipLevels)
        mipLevel = pBLPInfos->infos.nbMipLevels - 1;
    // Declarations
    uint32_t width  = blp1_width(pBLPInfos, mipLevel);
    uint32_t height = blp1_height(pBLPInfos, mipLevel);
    color32_t *pDst = 0;
    uint32_t offset = pBLPInfos->header.offsets[mipLevel];
    uint32_t size   = pBLPInfos->header.lengths[mipLevel];
    uint8_t *pSrc = (uint8_t *)buffer + offset;
    switch (blp1_format(pBLPInfos)) {
        case BLP_FORMAT_JPEG:
            pDst = blp1_convert_jpeg(pSrc, &pBLPInfos->infos, size);
            /* Base.blp declares no alpha but stores zeros in the alpha band of lower mips. */
            if (pDst && force_opaque_jpeg_alpha && !pBLPInfos->header.alphaBits)
                FOR_LOOP(p, width * height) pDst[p].a = 255;
            break;
        case BLP_FORMAT_PALETTED_NO_ALPHA:
            pDst = blp1_convert_paletted_no_alpha(pSrc, &pBLPInfos->infos, width, height);
            break;
        case BLP_FORMAT_PALETTED_ALPHA_1:
            pDst = blp1_convert_paletted_alpha1(pSrc, &pBLPInfos->infos, width, height);
            break;
        case BLP_FORMAT_PALETTED_ALPHA_4:
            pDst = blp1_convert_paletted_alpha4(pSrc, &pBLPInfos->infos, width, height);
            break;
        case BLP_FORMAT_PALETTED_ALPHA_8:
            pDst = blp1_convert_paletted_separated_alpha(pSrc, &pBLPInfos->infos, width, height);
            break;
        default:
            assert(0);
            break;
    }

    return pDst;
}

static bool blp1_is_base_texture(cstring_t name) {
    static char const suffix[] = "textures\\base.blp";
    size_t const length = name ? strlen(name) : 0;
    size_t const suffix_length = sizeof(suffix) - 1;
    if (length < suffix_length ||
        (length > suffix_length && name[length - suffix_length - 1] != '\\' &&
         name[length - suffix_length - 1] != '/')) return false;
    FOR_LOOP(i, suffix_length) {
        char c = name[length - suffix_length + i] == '/' ? '\\' : name[length - suffix_length + i];
        if ((char)tolower((unsigned char)c) != suffix[i]) return false;
    }
    return true;
}

/* Pure-CPU BLP1 decode (all mip levels, zero GL calls); safe on worker threads. */
bool R_DecodeTextureBLP1(handle_t data, uint32_t filesize, cstring_t texture_name, decodedTexture_t *out) {
    /* No mip outlives upload. Heap metadata and its copy of the shared JPEG header used to leak per texture. */
    struct tInternalBLPInfos info, *pBLPInfos = &info;
    bool const force_opaque_jpeg_alpha = blp1_is_base_texture(texture_name);
    if (!data || !out || filesize < sizeof(struct tBLP1Header)) return false;
    memcpy(&pBLPInfos->header, data, sizeof(struct tBLP1Header));
    pBLPInfos->infos.nbMipLevels = 0;
    while (pBLPInfos->infos.nbMipLevels < 16 && pBLPInfos->header.offsets[pBLPInfos->infos.nbMipLevels])
        ++pBLPInfos->infos.nbMipLevels;
    if (pBLPInfos->header.type == 0) {
        memcpy(&pBLPInfos->infos.jpeg.headerSize, (uint8_t const *)data + sizeof(struct tBLP1Header), sizeof(uint32_t));
        pBLPInfos->infos.jpeg.header = (uint8_t const *)data + sizeof(struct tBLP1Header) + sizeof(uint32_t);
    } else {
        memcpy(&pBLPInfos->infos.palette, (uint8_t const *)data + sizeof(struct tBLP1Header), sizeof(pBLPInfos->infos.palette));
    }
    out->width = blp1_width(pBLPInfos, 0);
    out->height = blp1_height(pBLPInfos, 0);
    out->mip_count = 0;
    bool const jpeg = pBLPInfos->header.type == 0;
    FOR_LOOP(level, blp1_nbMipLevels(pBLPInfos)) {
        uint32_t const width = blp1_width(pBLPInfos, level);
        uint32_t const height = blp1_height(pBLPInfos, level);
        color32_t *pPixels = blp1_convert(data, filesize, pBLPInfos, level, force_opaque_jpeg_alpha);
        if (pPixels && out->mip_count < R_DECODED_MAX_MIPS) {
            /* stb already returns RGBA. Swapping it into a second BGRA image forced another swap on GLES. */
            out->mips[out->mip_count++] = (decodedMip_t){
                .pixels = pPixels, .width = width, .height = height, .level = level,
                .format = jpeg ? PIXEL_RGBA : PIXEL_BGRA, .stb_owned = jpeg,
            };
        }
    }
    return true;
}

texture_t *R_LoadTextureBLP1Named(handle_t data, uint32_t filesize, cstring_t texture_name) {
    decodedTexture_t dec = { 0 };
    if (!R_DecodeTextureBLP1(data, filesize, texture_name, &dec)) return NULL;
    return R_UploadDecodedTexture(&dec);
}

texture_t *R_LoadTextureBLP1(handle_t data, uint32_t filesize) {
    return R_LoadTextureBLP1Named(data, filesize, NULL);
}

color32_t *blp1_convert_jpeg(uint8_t* pSrc, struct tBLP1Infos* pInfos, uint32_t dataSize) {
    uint32_t const prefix = pInfos->jpeg.headerSize;
    uint8_t const *src = prefix ? pInfos->jpeg.header : pSrc;
    uint8_t *joined = NULL;
    int width, height;
    /* A contiguous first mip can go straight to stb. Later mips need the same prefix. */
    if (src + prefix != pSrc) {
        joined = ri.MemAlloc(prefix + dataSize);
        memcpy(joined, src, prefix);
        memcpy(joined + prefix, pSrc, dataSize);
        src = joined;
    }
    uint8_t *image = stbi_load_from_memory(src, (int)(prefix + dataSize), &width, &height, NULL, STBI_rgb_alpha);
    if (joined) ri.MemFree(joined);
    return (color32_t *)image;
}

color32_t *blp1_convert_paletted_separated_alpha(uint8_t* pSrc, struct tBLP1Infos* pInfos, uint32_t width, uint32_t height) {
    color32_t *pBuffer = ri.MemAlloc(sizeof(color32_t) * width * height);
    color32_t *pDst = pBuffer;
    uint8_t* pIndices = pSrc;
    uint8_t* pAlpha = pSrc + width * height;
    FOR_LOOP(y, height) {
        FOR_LOOP(x, width) {
            *pDst = pInfos->palette[*pIndices];
            pDst->a = *pAlpha;
            ++pIndices;
            ++pAlpha;
            ++pDst;
        }
    }
    return pBuffer;
}

color32_t *blp1_convert_paletted_alpha1(uint8_t* pSrc, struct tBLP1Infos* pInfos, uint32_t width, uint32_t height) {
    color32_t *pBuffer = ri.MemAlloc(sizeof(color32_t) * width * height);
    color32_t *pDst = pBuffer;
    uint8_t* pIndices = pSrc;
    uint8_t* pAlpha = pSrc + width * height;
    uint8_t counter = 0;
    FOR_LOOP(y, height) {
        FOR_LOOP(x, width) {
            *pDst = pInfos->palette[*pIndices];
            pDst->a = (*pAlpha & (1 << counter) ? 0xFF : 0x00);
            ++pIndices;
            ++pDst;
            ++counter;
            if (counter == 8) {
                ++pAlpha;
                counter = 0;
            }
        }
    }
    return pBuffer;
}

color32_t *blp1_convert_paletted_alpha4(uint8_t* pSrc, struct tBLP1Infos* pInfos, uint32_t width, uint32_t height) {
    color32_t *pBuffer = ri.MemAlloc(sizeof(color32_t) * width * height);
    color32_t *pDst = pBuffer;
    uint8_t* pIndices = pSrc;
    uint8_t* pAlpha = pSrc + width * height;
    uint8_t counter = 0;
    FOR_LOOP(y, height) {
        FOR_LOOP(x, width) {
            uint8_t a;
            *pDst = pInfos->palette[*pIndices];
            a = (uint8_t)((*pAlpha >> counter) & 0xF);
            pDst->a = (uint8_t)((a << 4) | a);
            ++pIndices;
            ++pDst;
            counter += 4;
            if (counter == 8) {
                ++pAlpha;
                counter = 0;
            }
        }
    }
    return pBuffer;
}

color32_t *blp1_convert_paletted_no_alpha(uint8_t* pSrc, struct tBLP1Infos* pInfos, uint32_t width, uint32_t height) {
    color32_t *pBuffer = ri.MemAlloc(sizeof(color32_t) * width * height);
    color32_t *pDst = pBuffer;
    uint8_t* pIndices = pSrc;
    FOR_LOOP(y, height) {
        FOR_LOOP(x, width) {
            *pDst = pInfos->palette[*pIndices];
            pDst->a = 0xFF;
            ++pIndices;
            ++pDst;
        }
    }
    return pBuffer;
}
