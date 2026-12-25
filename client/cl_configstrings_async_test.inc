/* Async first-sight model/image configstring lifecycle tests (#2308). */
typedef struct {
    PATHSTR name;
    bool optional;
    bool is_texture;
    void (*model_done)(model_t *, void *);
    void (*tex_done)(texture_t *, void *);
    void *ud;
} clAsyncTestJob_t;

static struct {
    clAsyncTestJob_t jobs[16];
    uint32_t job_count;
    uint32_t sync_model_loads, sync_tex_loads, releases, tex_releases, cancels;
    model_t *cached_model;
    texture_t *cached_tex;
    bool model_info_ok;
} cl_async_test;

static model_t *cl_async_test_load_model(cstring_t name) {
    (void)name;
    cl_async_test.sync_model_loads++;
    return NULL;
}
static texture_t *cl_async_test_load_tex(cstring_t name) {
    (void)name;
    cl_async_test.sync_tex_loads++;
    return NULL;
}
static void cl_async_test_release_model(model_t *m) { (void)m; cl_async_test.releases++; }
static void cl_async_test_release_tex(texture_t *t) { (void)t; cl_async_test.tex_releases++; }
static model_t *cl_async_test_find_model(cstring_t name) { (void)name; return cl_async_test.cached_model; }
static texture_t *cl_async_test_find_tex(cstring_t name) { (void)name; return cl_async_test.cached_tex; }
static bool cl_async_test_model_info(model_t *m, modelInfo_t *info) {
    (void)m;
    if (info) memset(info, 0, sizeof(*info));
    return cl_async_test.model_info_ok;
}
static bool cl_async_test_queue_model(cstring_t name, bool optional, void (*on_done)(model_t *, void *), void *ud) {
    if (cl_async_test.job_count >= 16) return false;
    clAsyncTestJob_t *j = &cl_async_test.jobs[cl_async_test.job_count++];
    memset(j, 0, sizeof(*j));
    strlcpy(j->name, name ? name : "", sizeof(j->name));
    j->optional = optional, j->model_done = on_done, j->ud = ud;
    return true;
}
static bool cl_async_test_queue_tex(cstring_t name, void (*on_done)(texture_t *, void *), void *ud) {
    if (cl_async_test.job_count >= 16) return false;
    clAsyncTestJob_t *j = &cl_async_test.jobs[cl_async_test.job_count++];
    memset(j, 0, sizeof(*j));
    strlcpy(j->name, name ? name : "", sizeof(j->name));
    j->is_texture = true, j->tex_done = on_done, j->ud = ud;
    return true;
}
static void cl_async_test_cancel(void) { cl_async_test.cancels++; }

static refExport_t cl_async_test_install_mock(void) {
    refExport_t saved = re;
    memset(&cl_async_test, 0, sizeof(cl_async_test));
    cl_async_test.model_info_ok = true;
    re.LoadModel = cl_async_test_load_model;
    re.LoadTexture = cl_async_test_load_tex;
    re.ReleaseModel = cl_async_test_release_model;
    re.ReleaseTexture = cl_async_test_release_tex;
    re.FindCachedModel = cl_async_test_find_model;
    re.FindCachedTexture = cl_async_test_find_tex;
    re.GetModelInfo = cl_async_test_model_info;
    re.QueueModelLoad = cl_async_test_queue_model;
    re.QueueTextureLoad = cl_async_test_queue_tex;
    re.CancelAsyncLoads = cl_async_test_cancel;
    return saved;
}

TEST(client_async, update_configstring_queues_uncached_model_and_portrait_without_sync_load) {
    uint32_t const slot = 5;
    refExport_t saved_re = cl_async_test_install_mock();
    model_t *saved_m = cl.models[slot], *saved_p = cl.portraits[slot];
    PATHSTR saved_cs;
    uint32_t const saved_gen = cl.entities_generation;
    model_t fake_model = { 0 }, fake_portrait = { 0 };

    strlcpy(saved_cs, cl.configstrings[CS_MODELS + slot], sizeof(saved_cs));
    cl.models[slot] = cl.portraits[slot] = NULL;
    cl.entities_generation = 10;
    strlcpy(cl.configstrings[CS_MODELS + slot], "Units\\Human\\Knight\\Knight.mdx", sizeof(cl.configstrings[0]));

    CL_UpdateConfigString(CS_MODELS + slot, "");
    T_EQ(cl_async_test.sync_model_loads, 0);
    T_EQ(cl_async_test.job_count, 2);
    if (cl_async_test.job_count == 2) {
        T_STREQ(cl_async_test.jobs[0].name, "Units\\Human\\Knight\\Knight.mdx");
        T_ASSERT(!cl_async_test.jobs[0].optional);
        T_STREQ(cl_async_test.jobs[1].name, "Units\\Human\\Knight\\Knight_Portrait.mdx");
        T_ASSERT(cl_async_test.jobs[1].optional);
        uint32_t const before_gen = cl.entities_generation;
        cl_async_test.jobs[0].model_done(&fake_model, cl_async_test.jobs[0].ud);
        T_ASSERT(cl.models[slot] == &fake_model);
        T_ASSERT(cl.entities_generation != before_gen);
        cl_async_test.jobs[1].model_done(&fake_portrait, cl_async_test.jobs[1].ud);
        T_ASSERT(cl.portraits[slot] == &fake_portrait);
    }

    cl.models[slot] = saved_m, cl.portraits[slot] = saved_p;
    strlcpy(cl.configstrings[CS_MODELS + slot], saved_cs, sizeof(cl.configstrings[0]));
    cl.entities_generation = saved_gen;
    re = saved_re;
}

TEST(client_async, slot_overwrite_discards_stale_completion_and_releases_model) {
    uint32_t const slot = 6;
    refExport_t saved_re = cl_async_test_install_mock();
    model_t *saved_m = cl.models[slot], *saved_p = cl.portraits[slot];
    PATHSTR saved_cs;
    model_t model_a = { 0 }, model_b = { 0 };

    strlcpy(saved_cs, cl.configstrings[CS_MODELS + slot], sizeof(saved_cs));
    cl.models[slot] = cl.portraits[slot] = NULL;
    strlcpy(cl.configstrings[CS_MODELS + slot], "Units\\Human\\Footman\\Footman.mdx", sizeof(cl.configstrings[0]));
    CL_UpdateConfigString(CS_MODELS + slot, "");
    T_EQ(cl_async_test.job_count, 2);

    strlcpy(cl.configstrings[CS_MODELS + slot], "Units\\Human\\Knight\\Knight.mdx", sizeof(cl.configstrings[0]));
    CL_UpdateConfigString(CS_MODELS + slot, "Units\\Human\\Footman\\Footman.mdx");
    T_EQ(cl_async_test.job_count, 4);

    if (cl_async_test.job_count == 4) {
        cl_async_test.jobs[0].model_done(&model_a, cl_async_test.jobs[0].ud);
        T_NULL(cl.models[slot]);
        T_EQ(cl_async_test.releases, 1);
        cl_async_test.jobs[2].model_done(&model_b, cl_async_test.jobs[2].ud);
        T_ASSERT(cl.models[slot] == &model_b);
    }

    cl.models[slot] = saved_m, cl.portraits[slot] = saved_p;
    strlcpy(cl.configstrings[CS_MODELS + slot], saved_cs, sizeof(cl.configstrings[0]));
    re = saved_re;
}

TEST(client_async, invalid_portrait_dropped_and_cache_hit_binds_synchronously) {
    uint32_t const slot = 7;
    refExport_t saved_re = cl_async_test_install_mock();
    model_t *saved_m = cl.models[slot], *saved_p = cl.portraits[slot];
    PATHSTR saved_cs;
    model_t cached = { 0 }, bad_portrait = { 0 };

    strlcpy(saved_cs, cl.configstrings[CS_MODELS + slot], sizeof(saved_cs));
    cl.models[slot] = cl.portraits[slot] = NULL;
    cl_async_test.cached_model = &cached;
    cl_async_test.model_info_ok = false;
    strlcpy(cl.configstrings[CS_MODELS + slot], "Units\\Orc\\Grunt\\Grunt.mdx", sizeof(cl.configstrings[0]));

    CL_UpdateConfigString(CS_MODELS + slot, "");
    T_ASSERT(cl.models[slot] == &cached);
    T_NULL(cl.portraits[slot]);
    T_EQ(cl_async_test.sync_model_loads, 0);
    T_EQ(cl_async_test.releases, 1); /* invalid cached portrait was dropped immediately */

    /* Now test uncached model + invalid async portrait callback. */
    cl_async_test.cached_model = NULL;
    cl.models[slot] = cl.portraits[slot] = NULL;
    cl_async_test.job_count = 0;
    cl_async_test.releases = 0;
    CL_UpdateConfigString(CS_MODELS + slot, "");
    T_EQ(cl_async_test.job_count, 2);
    if (cl_async_test.job_count == 2) {
        cl_async_test.jobs[1].model_done(&bad_portrait, cl_async_test.jobs[1].ud);
        T_NULL(cl.portraits[slot]);
        T_EQ(cl_async_test.releases, 1);
    }

    cl.models[slot] = saved_m, cl.portraits[slot] = saved_p;
    strlcpy(cl.configstrings[CS_MODELS + slot], saved_cs, sizeof(cl.configstrings[0]));
    re = saved_re;
}

TEST(client_async, cancel_async_assets_invokes_renderer_cancel_and_invalidates_tokens) {
    uint32_t const slot = 8;
    refExport_t saved_re = cl_async_test_install_mock();
    model_t *saved_m = cl.models[slot], *saved_p = cl.portraits[slot];
    PATHSTR saved_cs;
    model_t stale_model = { 0 };

    strlcpy(saved_cs, cl.configstrings[CS_MODELS + slot], sizeof(saved_cs));
    cl.models[slot] = cl.portraits[slot] = NULL;
    strlcpy(cl.configstrings[CS_MODELS + slot], "Units\\Undead\\Ghoul\\Ghoul.mdx", sizeof(cl.configstrings[0]));

    CL_UpdateConfigString(CS_MODELS + slot, "");
    T_EQ(cl_async_test.job_count, 2);
    CL_CancelAsyncAssets();
    T_EQ(cl_async_test.cancels, 1);
    if (cl_async_test.job_count == 2) {
        cl_async_test.jobs[0].model_done(&stale_model, cl_async_test.jobs[0].ud);
        T_NULL(cl.models[slot]);
        T_EQ(cl_async_test.releases, 1);
    }

    cl.models[slot] = saved_m, cl.portraits[slot] = saved_p;
    strlcpy(cl.configstrings[CS_MODELS + slot], saved_cs, sizeof(cl.configstrings[0]));
    re = saved_re;
}

TEST(client_async, update_image_configstring_queues_uncached_texture_without_sync_load) {
    uint32_t const slot = 9;
    refExport_t saved_re = cl_async_test_install_mock();
    texture_t const *saved_t = cl.pics[slot];
    PATHSTR saved_cs;
    texture_t *fake_tex = (texture_t *)(uintptr_t)0x1234;

    strlcpy(saved_cs, cl.configstrings[CS_IMAGES + slot], sizeof(saved_cs));
    cl.pics[slot] = NULL;
    strlcpy(cl.configstrings[CS_IMAGES + slot], "ReplaceableTextures\\CommandButtons\\BTNMove.blp", sizeof(cl.configstrings[0]));

    CL_UpdateConfigString(CS_IMAGES + slot, "");
    T_EQ(cl_async_test.sync_tex_loads, 0);
    T_EQ(cl_async_test.job_count, 1);
    if (cl_async_test.job_count == 1) {
        T_ASSERT(cl_async_test.jobs[0].is_texture);
        T_STREQ(cl_async_test.jobs[0].name, "ReplaceableTextures\\CommandButtons\\BTNMove.blp");
        cl_async_test.jobs[0].tex_done(fake_tex, cl_async_test.jobs[0].ud);
        T_ASSERT(cl.pics[slot] == fake_tex);
    }

    cl.pics[slot] = saved_t;
    strlcpy(cl.configstrings[CS_IMAGES + slot], saved_cs, sizeof(cl.configstrings[0]));
    re = saved_re;
}

/* The host tells the client configstring number `index` as the wire has it. */
static void cl_async_test_tell(uint32_t number, cstring_t value) {
    uint8_t buf[MAX_PATHLEN + 8];
    sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf) };
    MSG_WriteConfigString(&msg, number, value);
    msg.readcount = 1; /* behind svc_configstring */
    CL_ParseConfigString(&msg);
}

/* A game names all that its map can bring (CS_LATER, #2207). Such a file loads when something first shows it, once, and
 * a seek in a replay, which reads the names again, keeps it. */
TEST(client_async, a_later_name_loads_its_file_when_it_is_first_shown) {
    uint32_t const slot = 9, index = CS_IMAGES + slot;
    refExport_t const saved_re = cl_async_test_install_mock();
    texture_t const *const saved_pic = cl.pics[slot];
    texture_t *const fake_tex = (texture_t *)(uintptr_t)0x1234;
    bool const saved_prepped = cl.refresh_prepped;
    PATHSTR saved_cs;

    strlcpy(saved_cs, cl.configstrings[index], sizeof(saved_cs));
    cl.pics[slot] = NULL, cl.refresh_prepped = true, *cl.configstrings[index] = '\0';
    cl_async_test_tell(index | CS_LATER, "Later.blp");
    T_STREQ(cl.configstrings[index], "Later.blp");
    T_ASSERT(cl.named[index] && cl.later[index]);
    T_EQ(cl_async_test.job_count, 0);
    T_ASSERT(!CL_Pic(slot)); /* empty while it loads, as for any art on its way */
    T_ASSERT(!CL_Pic(slot));
    T_EQ(cl_async_test.job_count, 1);
    if (cl_async_test.job_count) cl_async_test.jobs[0].tex_done(fake_tex, cl_async_test.jobs[0].ud);
    T_ASSERT(CL_Pic(slot) == fake_tex);

    cl_async_test_tell(index | CS_LATER, "Later.blp");
    T_ASSERT(CL_Pic(slot) == fake_tex && !cl.named[index] && cl.later[index]);
    T_EQ(cl_async_test.job_count, 1);
    T_EQ(cl_async_test.tex_releases, 0);
    cl_async_test_tell(index, "Now.blp"); /* without the flag its file loads at once */
    T_EQ(cl_async_test.job_count, 2);
    T_ASSERT(!cl.later[index]);

    CL_CancelAsyncAssets(); /* nobody finishes the second one */
    cl.pics[slot] = saved_pic, cl.refresh_prepped = saved_prepped, cl.later[index] = cl.named[index] = false;
    strlcpy(cl.configstrings[index], saved_cs, sizeof(saved_cs));
    re = saved_re;
}

/* A label's text names pictures by number, and the renderer reads the table itself (SCR_LabelIcons). */
TEST(client_async, a_label_asks_for_the_pictures_in_its_text) {
    uiLabel_t const icons = { .flags = UILABEL_ICONS }, plain = { 0 };
    refExport_t const saved_re = cl_async_test_install_mock();
    cl.named[CS_IMAGES + 7] = cl.named[CS_IMAGES + 9] = true;
    strlcpy(cl.configstrings[CS_IMAGES + 7], "First.blp", sizeof(cl.configstrings[0]));
    strlcpy(cl.configstrings[CS_IMAGES + 9], "Second.blp", sizeof(cl.configstrings[0]));
    T_ASSERT(!SCR_LabelIcons(&plain, "<Icon,7>")); /* a map's own text shows as it is written */
    T_EQ(cl_async_test.job_count, 0);
    T_ASSERT(SCR_LabelIcons(&icons, "<Icon,7> 205 <Icon,9> 0 <Icon,") == cl.pics);
    T_EQ(cl_async_test.job_count, 2);
    T_ASSERT(!cl.named[CS_IMAGES + 7] && !cl.named[CS_IMAGES + 9]);
    CL_CancelAsyncAssets(); /* nobody finishes these two */
    *cl.configstrings[CS_IMAGES + 7] = *cl.configstrings[CS_IMAGES + 9] = '\0';
    re = saved_re;
}
