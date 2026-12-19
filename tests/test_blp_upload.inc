typedef texture_t *(*loadTexture_t)(handle_t data, uint32_t filesize);

/* Upload the first `size` bytes of a file from a block of exactly that size, so a sanitizer sees a read past its end.
 * Returns whether the loader gave a texture; uploads are in upload_count and upload_mips. */
static bool load_cut_file(loadTexture_t load, void const *file, uint32_t size) {
    uint8_t *cut = malloc(size);
    memcpy(cut, file, size);
    ri.MemAlloc = test_alloc; ri.MemFree = test_free;
    r_bgra_internal = GL_RGBA;
    upload_count = 0;
    texture_t *texture = load(cut, size);
    test_free(texture);
    free(cut);
    return texture != NULL;
}

/* Fight of Characters 9.1a ships a JPEG BLP whose last mip is longer than what is left of the file: the decoder copied
 * 326 bytes past it. The picture itself is whole, so it still has to show. */
TEST(renderer_texture, blp1_jpeg_length_past_the_file_still_decodes) {
    struct { struct tBLP1Header hdr; uint32_t size; uint8_t soi[2], gap[8], data[sizeof(blp_jpeg) - 2]; } file = {
        .hdr = { .magic = ID_BLP1, .width = 1, .height = 1 }, .size = 2, .soi = { 0xff, 0xd8 } };
    memcpy(file.data, blp_jpeg + 2, sizeof(file.data));
    file.hdr.offsets[0] = offsetof(__typeof__(file), data);
    uint32_t const size = file.hdr.offsets[0] + sizeof(file.data);
    file.hdr.lengths[0] = sizeof(file.data) + 326;
    T_ASSERT(load_cut_file(R_LoadTextureBLP1, &file, size));
    T_EQ(upload_count, 1); T_EQ(upload_mips[0].pixels[0].r, 128);

    /* A mip that starts behind the file, and a JPEG smaller than the size the header gives, have no pixels to upload. */
    file.hdr.offsets[0] = size + 4;
    load_cut_file(R_LoadTextureBLP1, &file, size);
    T_EQ(upload_count, 0);
    file.hdr.offsets[0] = offsetof(__typeof__(file), data); file.hdr.width = 64;
    load_cut_file(R_LoadTextureBLP1, &file, size);
    T_EQ(upload_count, 0);

    /* The shared header's size comes from the file as well. */
    file.hdr.width = 1; file.size = size;
    T_ASSERT(!load_cut_file(R_LoadTextureBLP1, &file, size));
    file.size = UINT32_MAX;
    T_ASSERT(!load_cut_file(R_LoadTextureBLP1, &file, size));
    T_ASSERT(!load_cut_file(R_LoadTextureBLP1, &file, sizeof(file.hdr)));
}

/* A paletted mip that the file cuts off keeps the pixels it has; the rest read index 0 and alpha 0. */
TEST(renderer_texture, cut_off_paletted_blp_keeps_its_first_pixels) {
    struct { struct tBLP1Header hdr; color32_t pal[256]; uint8_t data[8]; } one = { .hdr = { .magic = ID_BLP1, .type = 1,
        .alphaBits = 8, .width = 4, .height = 1 }, .data = { 1, 1, 1, 1, 9, 9, 9, 9 } };
    struct { struct tBLP2Header hdr; uint8_t data[8]; } two = { .hdr = { .magic = ID_BLP2, .type = 1, .encoding = 1,
        .alphaDepth = 8, .width = 4, .height = 1 }, .data = { 1, 1, 1, 1, 9, 9, 9, 9 } };
    one.pal[1] = two.hdr.palette[1] = (color32_t){ 50, 60, 70, 0 };
    one.hdr.offsets[0] = offsetof(__typeof__(one), data); one.hdr.lengths[0] = 8;
    two.hdr.offsets[0] = offsetof(__typeof__(two), data); two.hdr.lengths[0] = 8;
    FOR_LOOP(format, 2) {
        uint32_t const start = format ? two.hdr.offsets[0] : one.hdr.offsets[0];
        void const *file = format ? (void const *)&two : (void const *)&one;
        loadTexture_t const load = format ? R_LoadTextureBLP2 : R_LoadTextureBLP1;
        T_ASSERT(load_cut_file(load, file, start + 2));
        T_EQ(upload_count, 1);
        T_EQ(upload_mips[0].pixels[0].g, 60); T_EQ(upload_mips[0].pixels[1].g, 60);
        T_EQ(upload_mips[0].pixels[2].g, 0); T_EQ(upload_mips[0].pixels[0].a, 0);
        T_ASSERT(load_cut_file(load, file, start + 8));
        T_EQ(upload_mips[0].pixels[3].g, 60); T_EQ(upload_mips[0].pixels[3].a, 9);
        T_ASSERT(!load_cut_file(load, file, start - 4)); /* no whole palette */
    }
    /* 65536 x 65536 pixels are 0 in 32 bits: the decoder filled a block of no size. */
    one.hdr.width = one.hdr.height = two.hdr.width = two.hdr.height = 65536;
    T_ASSERT(!load_cut_file(R_LoadTextureBLP1, &one, sizeof(one)));
    T_ASSERT(!load_cut_file(R_LoadTextureBLP2, &two, sizeof(two)));
}

/* Compressed DDS levels were checked against the file, uncompressed ones were not. */
TEST(renderer_texture, cut_off_uncompressed_dds_is_refused) {
    uint8_t file[128 + 8] = { 'D', 'D', 'S', ' ', 124, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 2 };
    file[76 + 4] = 0x40, file[76 + 12] = 32; /* RGB, 32 bits: red, green, blue and alpha from the lowest byte */
    file[76 + 16] = file[76 + 21] = file[76 + 26] = file[76 + 31] = 0xff;
    T_ASSERT(load_cut_file(R_LoadTextureDDS, file, sizeof(file)));
    T_EQ(upload_count, 1);
    T_ASSERT(!load_cut_file(R_LoadTextureDDS, file, sizeof(file) - 4));
    T_EQ(upload_count, 0);
}

/* Split the JPEG after SOI to exercise the shared header and a non-contiguous mip payload. */
TEST(renderer_texture, blp1_jpeg_upload_owns_only_texture_and_join_buffer) {
    struct {
        struct tBLP1Header hdr;
        uint32_t size;
        uint8_t prefix[2], gap[8], data[sizeof(blp_jpeg)];
    } file = { .hdr = { .magic = ID_BLP1, .width = 1, .height = 1 }, .size = 2 };
    memcpy(file.prefix, blp_jpeg, file.size);
    memcpy(file.data, blp_jpeg + file.size, sizeof(blp_jpeg) - file.size - 3);
    /* Change the sole DC symbol after the quantization table to category 4. Four six-bit blocks encode
     * B,G,R,A coefficients +8,+12,-8,-12 so swapping red and blue would be visible. */
    file.data[69 + 21] = 4;
    memcpy(file.data + sizeof(file.data) - 5, (uint8_t[]){ 0x41, 0x83, 0x86, 0xff, 0xd9 }, 5);
    file.hdr.offsets[0] = offsetof(__typeof__(file), data);
    file.hdr.lengths[0] = sizeof(file.data);
    ri.MemAlloc = test_alloc;
    ri.MemFree = test_free;
    r_bgra_internal = GL_RGBA;
    alloc_count = free_count = upload_count = 0;
    test_free(R_LoadTextureBLP1(&file, sizeof(file)));
    T_EQ(upload_count, 1);
    T_EQ(upload_pixel.r, 127);
    T_EQ(upload_pixel.g, 130);
    T_EQ(upload_pixel.b, 129);
    T_EQ(upload_pixel.a, 127);
    T_EQ(upload_format, GL_RGBA);
    T_EQ(free_count, alloc_count);
    T_EQ(alloc_count, 2);

    /* A mip immediately after its header needs no join buffer, even on a backend without BGRA uploads. */
    r_bgra_internal = 0;
    file.hdr.offsets[0] = offsetof(__typeof__(file), gap);
    memmove((uint8_t *)&file + file.hdr.offsets[0], file.data, sizeof(file.data));
    alloc_count = free_count = upload_count = 0;
    test_free(R_LoadTextureBLP1(&file, sizeof(file)));
    T_EQ(upload_count, 1);
    T_EQ(upload_pixel.r, 127);
    T_EQ(upload_pixel.b, 129);
    T_EQ(alloc_count, 1);
    T_EQ(free_count, alloc_count);
}
