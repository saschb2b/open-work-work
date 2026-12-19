/* Squares that face the sun on bones of other scales and turns, read off 1.29.2 (#3105, tools/parity/probes/layer-light.py).
 * It takes the average of a vertex's bones and does not normalise the result. A mesh of one matrix group is lit by the
 * inverse transpose of it (half as large a bone shows twice the sunlight), one of several groups by the matrix itself
 * (half as large a bone, half the sunlight). An entity's own scale changes nothing. */
typedef struct { vec3_t scale; float turn; } litBone_t;

static mat4_t lit_bone(litBone_t const *bone) {
    mat4_t m;
    Matrix4_identity(&m);
    Matrix4_rotate(&m, &(vec3_t){ bone->turn, 0, 0 }, ROTATE_XYZ);
    Matrix4_scale(&m, &bone->scale);
    return m;
}

TEST(renderer_shadow_pixels, bones_scale_the_light_on_a_model) {
    static struct { litBone_t bone[2]; vec3_t normal; float entity, sun; bool groups; } const cases[] = {
        { { { { 1, 1, 1 } } }, { 0, 0, 1 }, 1, 1 },
        { { { { 0.5f, 0.5f, 0.5f } } }, { 0, 0, 1 }, 1, 2 },
        { { { { 4, 4, 4 } } }, { 0, 0, 1 }, 1, 0.25f },
        { { { { 1, 1, 4 } } }, { 0, 0, 1 }, 1, 0.25f },
        { { { { 4, 4, 1 } } }, { 0, 0, 1 }, 1, 1 },
        { { { { 4, 4, 1 } } }, { 0.7071f, 0, 0.7071f }, 1, 0.7071f },
        { { { { 1, 1, 1 } } }, { 0, 0, 0.5f }, 1, 0.5f },
        { { { { 1, 1, 1 } } }, { 0, 0, 1 }, 3, 1 },
        { { { { 1, 1, 1 }, 60 }, { { 1, 1, 1 }, -60 } }, { 0, 0, 1 }, 1, 2 },
        { { { { 1, 1, 1 } }, { { 4, 4, 4 } } }, { 0, 0, 1 }, 1, 0.4f },
        { { { { 1, 1, 1 } } }, { 0, 0, 1 }, 1, 1, true },
        { { { { 0.5f, 0.5f, 0.5f } } }, { 0, 0, 1 }, 1, 0.5f, true },
        { { { { 1.5f, 1.5f, 1.5f } } }, { 0, 0, 1 }, 1, 1.5f, true },
        { { { { 1, 1, 4 } } }, { 0.7071f, 0, 0.1768f }, 1, 0.7071f, true },
        { { { { 4, 4, 1 } } }, { 0, 0, 1 }, 1, 1, true },
        { { { { 1, 1, 1 } } }, { 0, 0, 0.5f }, 1, 0.5f, true },
        { { { { 1, 1, 1 } } }, { 0, 0, 1 }, 3, 1, true },
        { { { { 1, 1, 1 }, 60 }, { { 1, 1, 1 }, -60 } }, { 0, 0, 1 }, 1, 0.5f, true },
        { { { { 0.5f, 0.5f, 0.5f } }, { { 1, 1, 1 } } }, { 0, 0, 1 }, 1, 0.75f, true },
    };
    SDL_Window *window = pixels_window();
    if (!window) return;
    GLuint const tex = pixels_texture();
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, (uint8_t[]){ 255, 255, 255, 255 });
    glViewport(0, 0, 4, 4); glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glDisable(GL_BLEND);
    modelProg_t *shader = calloc(1, sizeof(*shader));
    R_LoadShader(&sd_model, NULL, shader);
    modelState_t *s = &shader->state;
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) FOR_LOOP(mode, LIGHTING_COUNT) {
        bool const two = cases[i].bone[1].scale.x > 0;
        vertex_t quad[6] = { 0 };
        R_AddQuad(quad, &(rect_t){ -20, -20, 40, 40 }, &(rect_t){ 0, 0, 1, 1 }, COLOR32_WHITE, 0);
        FOR_LOOP(v, 6) {
            quad[v].normal = cases[i].normal;
            quad[v].skin[1] = 1, quad[v].boneWeight[0] = two ? 128 : 255, quad[v].boneWeight[1] = two ? 127 : 0;
        }
        buffer_t *buf = R_MakeVertexArrayObject(quad, 6);
        s->boneCount = 2, s->manyGroups = cases[i].groups;
        FOR_LOOP(b, 2) s->bones[b] = lit_bone(&cases[i].bone[two ? b : 0]);
        Matrix4_identity(&s->viewProjection);
        s->viewProjection.v[10] = 0; /* depth is of no interest */
        Matrix4_identity(&s->lightMatrix); Matrix4_identity(&s->textureMatrix); Matrix4_identity(&s->model);
        Matrix4_scale(&s->model, &(vec3_t){ cases[i].entity, cases[i].entity, cases[i].entity });
        Matrix3_normal(&s->normalMatrix, &s->model);
        s->uvMatrix = (mat3_t){ .v = { 1, 0, 0, 0, 1, 0, 0, 0, 1 } };
        s->layerAlpha = 1, s->geosetColor = (vec4_t){ 1, 1, 1, 1 }, s->scene.mode = mode, s->scene.eye.z = 50;
        modelLighting_t sun = { .count = 1, .lights = { { .type = R_MODEL_LIGHT_DIRECT, .dir = { 0, 0, 1 },
            .color = { 0.4f, 0.4f, 0.4f }, .intensity = 1, .ambient = { 0.1f, 0.1f, 0.1f }, .ambient_intensity = 1 } } };
        R_SetModelLighting(shader, &sun);
        R_ApplyShader(shader);
        glClear(GL_COLOR_BUFFER_BIT);
        R_DrawBuffer(buf, 6);
        color32_t shown;
        static color32_t enhanced;
        glReadPixels(1, 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, &shown);
        T_EQ(glGetError(), GL_NO_ERROR);
        if (mode == LIGHTING_CLASSIC) {
            float const light = 255 * (0.1f + 0.4f * cases[i].sun);
            T_ASSERT(fabsf(shown.g - light) <= 2);
        } else if (i == 0) enhanced = shown;
        else if (cases[i].normal.x == 0) T_ASSERT(abs(shown.g - enhanced.g) <= 1); /* only the direction counts there */
        R_ReleaseVertexArrayObject(buf);
    }
    R_DeleteShader(&shader->prog);
    free(shader);
    glDeleteTextures(1, &tex);
    pixels_close(window);
}
