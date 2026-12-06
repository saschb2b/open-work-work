/*
 * maptool_regions.inc - maptool -regions and -cameras (included by maptool.c): a map's war3map.w3r regions and
 * war3map.w3c cameras against what World Editor 1.29.2 gives a new one (games/warcraft-3/common/w3_regions.c), and
 * -add, which adds one of each as the editor does. docs/editor.md#regions-and-cameras.
 */

/* The game's default view (rotation 90, angle of attack 304, distance 1650, field of view 70, far clipping 5000), which
 * -cameras counts and -add gives a new camera; its target is the caller's. */
static w3cCamera_t const maptool_default_view = {
    .rotation = 90, .aoa = 304, .distance = 1650, .fov = 70, .farz = 5000, .nearz = W3_CAMERA_NEAR
};

/* A decoded file of the map, or NULL with the reason printed. */
static void *MapTool_File(w3MapDoc_t *doc, cstring_t name, cstring_t tool, cstring_t map) {
    w3MapFile_t const *f = W3Map_Find(doc, name);
    if (!f || !f->data) printf("%s %s: no %s the codecs read\n", tool, map, name);
    return f ? f->data : NULL;
}

/* -regions: every region of war3map.w3r against the rules (grid, size, end byte, index, a weather effect of the -data
 * archives' TerrainArt\Weather.slk, a sound of the map's war3map.w3s), and the regions still named "<word> NNN": how
 * many have their index as NNN and World Editor's colour. -v names the first region breaking each rule. The exit
 * status is 1 only when the map or a file cannot be read. */
static int MapTool_Regions(cstring_t mpq, cstring_t map, bool verbose) {
    uint32_t size, broken[W3_RR_COUNT] = { 0 }, first[W3_RR_COUNT] = { 0 }, kept = 0, named = 0, numbered = 0;
    uint32_t colored = 0, next = 0, n;
    char err[160] = "";
    w3MapDoc_t doc;
    mapToolTileRow_t *weather = NULL;
    uint8_t *data = MapTool_ReadMap(mpq, map, &size);
    if (!data || !W3Map_Open(&doc, data, size, err, sizeof(err))) {
        printf("regions %s: %s\n", map, data ? err : "cannot read the map");
        if (data) W3Map_Free(&doc);
        return free(data), 1;
    }
    W3Map_Decode(&doc);
    w3rFile_t const *w3r = MapTool_File(&doc, "war3map.w3r", "regions", map);
    uint32_t const nw = MapTool_Table("TerrainArt\\Weather.slk", maptool_tile_schema, &weather);
    uint32_t *ids = nw ? malloc(nw * sizeof(*ids)) : NULL;
    FOR_LOOP(i, ids ? nw : 0) ids[i] = weather[i].id;
    w3MapFile_t const *w3s = W3Map_Find(&doc, "war3map.w3s");
    w3RegionSite_t const site = { .weather = ids, .num_weather = ids ? nw : 0, .w3s = w3s ? w3s->data : NULL };
    FOR_LOOP(i, w3r ? ARRAY_COUNT(w3r->regions) : 0) {
        w3rRegion_t const *r = &w3r->regions[i];
        uint32_t const mask = W3_RegionCheck(w3r, i, &site);
        next = MAX(next, r->index + 1), kept += !mask;
        FOR_LOOP(k, W3_RR_COUNT) if (mask & 1u << k) first[k] = broken[k]++ ? first[k] : i;
        if (!W3_NameNumber(r->name, NULL, &n)) continue;
        named++, numbered += n == r->index;
        colored += !memcmp(r->color, w3_region_color, sizeof(w3_region_color));
    }
    if (w3r) {
        printf("regions %s: %u regions, %u keep every rule; ", map, ARRAY_COUNT(w3r->regions), kept);
        printf("next index %u; %u named \"<word> NNN\", %u of them NNN their index, ", next, named, numbered);
        printf("%u in World Editor's colour\n", colored);
    }
    FOR_LOOP(k, w3r ? W3_RR_COUNT : 0) {
        w3rRegion_t const *r = &w3r->regions[first[k]];
        cstring_t const name = r->name ? r->name : "", weather = r->weather ? (char const *)&r->weather : "-";
        if (!broken[k]) continue;
        printf("  %-9s %8u", W3_RegionRuleName((w3RegionRule_t)k), broken[k]);
        if (verbose) printf("  first #%u \"%s\" index %u", first[k], name, r->index);
        if (verbose) printf(" (%.2f, %.2f, %.2f, %.2f)", r->rect[0], r->rect[1], r->rect[2], r->rect[3]);
        if (verbose) printf(" weather %.4s sound \"%s\"", weather, r->sound ? r->sound : "");
        if (verbose) printf(" colour %02x%02x%02x%02x", r->color[0], r->color[1], r->color[2], r->color[3]);
        printf("\n");
    }
    free(ids), free(weather), W3Map_Free(&doc), free(data);
    return w3r ? 0 : 1;
}

/* -cameras: every camera of war3map.w3c against the rules World Editor's own values keep (near clipping 100, no roll,
 * no z offset), the cameras still named "<word> NNN" and their numbers, and how many hold the game's default view
 * (maptool_default_view). The exit status is 1 only when the map or its war3map.w3c cannot be read. */
static int MapTool_Cameras(cstring_t mpq, cstring_t map, bool verbose) {
    uint32_t size, broken[W3_CR_COUNT] = { 0 }, first[W3_CR_COUNT] = { 0 }, kept = 0, named = 0, stock = 0, n;
    uint32_t next = W3_FIRST_CAMERA;
    char err[160] = "";
    w3MapDoc_t doc;
    uint8_t *data = MapTool_ReadMap(mpq, map, &size);
    if (!data || !W3Map_Open(&doc, data, size, err, sizeof(err))) {
        printf("cameras %s: %s\n", map, data ? err : "cannot read the map");
        if (data) W3Map_Free(&doc);
        return free(data), 1;
    }
    W3Map_Decode(&doc);
    w3cFile_t const *w3c = MapTool_File(&doc, "war3map.w3c", "cameras", map);
    FOR_LOOP(i, w3c ? ARRAY_COUNT(w3c->cameras) : 0) {
        w3cCamera_t const *c = &w3c->cameras[i];
        uint32_t const mask = W3_CameraCheck(c);
        kept += !mask;
        FOR_LOOP(k, W3_CR_COUNT) if (mask & 1u << k) first[k] = broken[k]++ ? first[k] : i;
        if (W3_NameNumber(c->name, NULL, &n)) named++, next = MAX(next, n + 1);
        w3cCamera_t const *v = &maptool_default_view;
        stock += c->rotation == v->rotation && c->aoa == v->aoa && c->distance == v->distance && c->fov == v->fov &&
                 c->farz == v->farz;
    }
    if (w3c) {
        printf("cameras %s: %u cameras, %u keep every rule; ", map, ARRAY_COUNT(w3c->cameras), kept);
        printf("%u named \"<word> NNN\", next number %03u; %u hold the game's default view\n", named, next, stock);
    }
    FOR_LOOP(k, w3c ? W3_CR_COUNT : 0) {
        w3cCamera_t const *c = &w3c->cameras[first[k]];
        if (!broken[k]) continue;
        printf("  %-9s %8u", W3_CameraRuleName((w3CameraRule_t)k), broken[k]);
        if (verbose) printf("  first #%u \"%s\"", first[k], c->name ? c->name : "");
        if (verbose) printf(" target (%.2f, %.2f) z offset %.2f", c->target[0], c->target[1], c->zoffset);
        if (verbose) printf(" roll %.2f near %.2f", c->roll, c->nearz);
        printf("\n");
    }
    W3Map_Free(&doc), free(data);
    return w3c ? 0 : 1;
}

/* A record at the end of a decoded file's list; false when it does not fit in memory. */
static bool MapTool_Append(void **list, uint32_t *count, void const *rec, size_t size) {
    uint8_t *grown = realloc(*list, (*count + 1) * size);
    if (!grown) return false;
    memcpy(grown + *count * size, rec, size), *list = grown, ++*count;
    return true;
}

/* -add: the map with a region of rect and a camera of the game's default view on at added as the editor's Region and
 * Camera palettes add them (W3_NewRegion, W3_NewCamera), named as the English World Editor names them ("Region NNN",
 * "Camera NNN": the 1.29.2 maps' words), then written to save. The exit status is 0 only when both keep their rules
 * and the map is saved. */
static int MapTool_Add(cstring_t mpq, cstring_t map, float const rect[4], float const at[2], cstring_t save) {
    uint32_t size;
    char err[160] = "";
    w3MapDoc_t doc;
    w3rRegion_t r = { 0 };
    w3cCamera_t c = { 0 }, view = maptool_default_view;
    uint8_t *data = MapTool_ReadMap(mpq, map, &size);
    if (!data || !W3Map_Open(&doc, data, size, err, sizeof(err))) {
        printf("add %s: %s\n", map, data ? err : "cannot read the map");
        if (data) W3Map_Free(&doc);
        return free(data), 1;
    }
    W3Map_Decode(&doc);
    w3rFile_t *w3r = MapTool_File(&doc, "war3map.w3r", "add", map);
    w3cFile_t *w3c = MapTool_File(&doc, "war3map.w3c", "add", map);
    view.target[0] = at[0], view.target[1] = at[1];
    bool const made = w3r && w3c && W3_NewRegion(w3r, "Region", rect, &r) && W3_NewCamera(w3c, "Camera", &view, &c);
    bool ok = made && MapTool_Append((void **)&w3r->regions, &ARRAY_COUNT(w3r->regions), &r, sizeof(r));
    if (!ok) W3_ReleaseRecord(W3F_W3R, &r);
    if (!(ok = ok && MapTool_Append((void **)&w3c->cameras, &ARRAY_COUNT(w3c->cameras), &c, sizeof(c))))
        W3_ReleaseRecord(W3F_W3C, &c);
    w3RegionSite_t const site = { 0 };
    uint32_t const broken = ok ? W3_RegionCheck(w3r, ARRAY_COUNT(w3r->regions) - 1, &site) | W3_CameraCheck(&c) : 1;
    if (ok) printf("add %s: %s index %u, %s\n", map, r.name, r.index, c.name);
    if (!ok || broken) printf("add %s: %s\n", map, ok ? "a rule broken" : "cannot add them");
    if (ok && !broken && !W3Map_Save(&doc, save, err, sizeof(err))) printf("add: save failed: %s\n", err), ok = false;
    W3Map_Free(&doc), free(data);
    return !ok || broken;
}
