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
