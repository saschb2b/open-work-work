/* GL as the ground's shadow grid uses it (test_renderer_ground_shade.inc): the texels it uploaded, whole or in part,
 * and the picture it reads back. Included by test_renderer_model.c ahead of r_texture.c. */
#define TEST_SHADE_SIDE 32 // texels along the grid kept here: two pieces of 16, enough for a seam
static color32_t test_shade[TEST_SHADE_SIDE * TEST_SHADE_SIDE];
static color32_t const *test_shade_picture; /* what glReadPixels answers */
static uint32_t test_shade_updates, test_shade_reads;

static void test_shade_write(GLint x, GLint y, GLsizei w, GLsizei h, color32_t const *pixels) {
    if (x + w > TEST_SHADE_SIDE || y + h > TEST_SHADE_SIDE) return;
    FOR_LOOP(row, (uint32_t)h) memcpy(test_shade + (y + row) * TEST_SHADE_SIDE + x, pixels + row * w, w * sizeof(*pixels));
}
static void test_texsubimage(GLenum target, GLint level, GLint x, GLint y, GLsizei w, GLsizei h, GLenum format,
                             GLenum type, void const *data) {
    T_ASSERT(target == GL_TEXTURE_2D && !level && format == GL_RGBA && type == GL_UNSIGNED_BYTE);
    test_shade_updates++;
    test_shade_write(x, y, w, h, data);
}
static void test_readpixels(GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum type, void *out) {
    T_ASSERT(!x && !y && format == GL_RGBA && type == GL_UNSIGNED_BYTE);
    test_shade_reads++;
    memcpy(out, test_shade_picture, w * h * sizeof(*test_shade_picture));
}
static void test_getinteger(GLenum name, GLint *out) { T_EQ(name, GL_FRAMEBUFFER_BINDING); *out = 0; }
static void test_genframebuffers(GLsizei n, GLuint *ids) { while (n--) *ids++ = 7; }
static void test_bindframebuffer(GLenum target, GLuint id) { (void)target; (void)id; }
static void test_framebuffertexture(GLenum target, GLenum to, GLenum kind, GLuint id, GLint level) {
    (void)target; (void)to; (void)kind; (void)id; (void)level;
}
static GLenum test_framebufferstatus(GLenum target) { (void)target; return GL_FRAMEBUFFER_COMPLETE; }
static void test_deleteframebuffers(GLsizei n, GLuint const *ids) { (void)n; (void)ids; }
#undef glTexSubImage2D
#undef glReadPixels
#undef glGetIntegerv
#undef glGenFramebuffers
#undef glBindFramebuffer
#undef glFramebufferTexture2D
#undef glCheckFramebufferStatus
#undef glDeleteFramebuffers
#define glTexSubImage2D test_texsubimage
#define glReadPixels test_readpixels
#define glGetIntegerv test_getinteger
#define glGenFramebuffers test_genframebuffers
#define glBindFramebuffer test_bindframebuffer
#define glFramebufferTexture2D test_framebuffertexture
#define glCheckFramebufferStatus test_framebufferstatus
#define glDeleteFramebuffers test_deleteframebuffers
