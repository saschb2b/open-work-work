/*
 * maptool_props.inc - maptool -props (included by maptool.c): war3map.w3i's camera bounds and texts against the Map
 * Properties dialog's rules (w3_props.c), and -set, -margins and -resize, which change them as the dialog does
 * (docs/editor/map-properties.md, docs/editor/map-size.md).
 */

/* -set FIELD=TEXT on war3map.w3i's text field of w3_prop_texts' name, as the Map Properties dialog sets it. */
static bool MapTool_Set(w3iFile_t *w3i, wtsFile_t *wts, cstring_t set) {
    cstring_t const eq = strchr(set, '=');
    FOR_LOOP(t, W3P_COUNT) {
        cstring_t const key = w3_prop_texts[t].key;
        if (eq && (size_t)(eq - set) == strlen(key) && !strncmp(set, key, strlen(key)))
            return W3_SetText(W3_PropText(w3i, t), wts, eq + 1);
    }
    printf("props: -set %s names no text field\n", set);
    return false;
}

/* -margins or -resize L,R,B,T into p; false when the four numbers do not read. */
static bool MapTool_Sides(mapToolProps_t *p, cstring_t opt, cstring_t arg) {
    bool const size = !strcmp(opt, "-resize");
    int32_t *v = size ? p->add : p->margins;
    bool const read = sscanf(arg, "%d,%d,%d,%d", &v[0], &v[1], &v[2], &v[3]) == 4;
    *(size ? &p->sized : &p->margined) = read;
    return read;
}

/* -resize: the map's terrain with p->add tiles more at its sides and every file after it, as the editor's Map Size
 * page with Modify Map Bounds (w3_resize.c, docs/editor/map-size.md); the camera margins are -margins' or stay. The
 * added pathing and shadows are built from the -data archives' tables. False, said, when the map is not resized. */
static bool MapTool_Resize(mapToolProps_t const *p, w3MapDoc_t *doc) {
    static cstring_t const names[] = { "war3map.w3e", "war3map.w3i", "war3map.wpm", "war3map.shd", "war3map.doo", "war3mapUnits.doo", "war3map.w3r", "war3map.w3c" };
    void *f[sizeof(names) / sizeof(*names)];
    char err[160] = "";
    w3PathTables_t path = { .read = MapTool_DataRead, .release = MapTool_DataRelease };
    w3ShadowTables_t shades = { .read = MapTool_DataRead, .release = MapTool_DataRelease };
    w3Resized_t gone;
    FOR_LOOP(i, sizeof(names) / sizeof(*names)) {
        w3MapFile_t const *file = W3Map_Find(doc, names[i]);
        f[i] = file ? file->data : NULL;
        if (file && !file->data) return printf("props %s: %s is kept as read, the map is not resized\n", p->map, names[i]), false;
    }
    bool const pathed = f[2] && W3_LoadPathTables(&path), shaded = f[3] && W3_LoadShadowTables(&shades);
    w3Resize_t const in = { .w3e = f[0], .w3i = f[1], .wpm = f[2], .shd = f[3], .doo = f[4], .units = f[5], .w3r = f[6], .w3c = f[7],
                            .path = pathed ? &path : NULL, .shadows = shaded ? &shades : NULL, .map = p->map };
    bool const ok = W3_Resize(&in, p->add, p->margined ? p->margins : in.w3i->margins, &gone, err, sizeof(err));
    if (!ok) printf("props %s: not resized: %s\n", p->map, err);
    W3_FreePathTables(&path), W3_FreeShadowTables(&shades);
    return ok;
}

/* -props: the playable area and camera bounds against the margins (w3_props.c), and how the texts are kept; after any
 * -set and -margins, which -save writes. Exit status 0 only when the bounds fit and every reference resolves. */
static int MapTool_Props(mapToolProps_t const *p) {
    uint32_t size, refs = 0, literal = 0, empty = 0, lost = 0;
    char err[160] = "";
    w3MapDoc_t doc;
    uint8_t *data = MapTool_ReadMap(p->mpq, p->map, &size);
    if (!data || !W3Map_Open(&doc, data, size, err, sizeof(err))) {
        printf("props %s: %s\n", p->map, data ? err : "cannot read the map");
        if (data) W3Map_Free(&doc);
        free(data);
        return 1;
    }
    W3Map_Decode(&doc);
    w3MapFile_t const *fi = W3Map_Find(&doc, "war3map.w3i"), *fe = W3Map_Find(&doc, "war3map.w3e");
    w3MapFile_t const *fs = W3Map_Find(&doc, "war3map.wts");
    w3iFile_t *w3i = fi ? fi->data : NULL;
    w3eFile_t const *w3e = fe ? fe->data : NULL;
    wtsFile_t *wts = fs ? fs->data : NULL;
    bool ok = w3i && w3e;
    if (!ok) printf("props %s: no war3map.w3i or war3map.w3e the codecs read\n", p->map);
    FOR_LOOP(i, ok ? p->num_sets : 0) ok &= MapTool_Set(w3i, wts, p->sets[i]);
    if (ok && p->sized) ok = MapTool_Resize(p, &doc);
    else if (ok && p->margined) memcpy(w3i->margins, p->margins, sizeof(w3i->margins)), W3_CameraBounds(w3i, w3e);
    FOR_LOOP(t, ok ? W3P_COUNT : 0) {
        cstring_t const v = *W3_PropText(w3i, t);
        bool const ref = v && !strncmp(v, "TRIGSTR_", 8);
        refs += ref && W3_TrigStr(wts, v) >= 0, lost += ref && W3_TrigStr(wts, v) < 0;
        empty += !v || !*v, literal += v && *v && !ref;
    }
    bool const fits = ok && W3_CameraFits(w3i, w3e);
    int32_t const *m = ok ? w3i->margins : NULL;
    cstring_t const form = "props %s: w3i %u, playable %ux%u, margins %d %d %d %d, camera bounds %s; texts: %u "
                           "references, %u literal, %u empty, %u unresolved; flags 0x%X\n";
    if (ok)
        printf(form, p->map, w3i->format, w3i->width, w3i->height, m[0], m[1], m[2], m[3], fits ? "fit" : "DIFFER", refs, literal, empty, lost, w3i->flags);
    if (ok && p->save && !W3Map_Save(&doc, p->save, err, sizeof(err))) printf("props: save failed: %s\n", err), ok = 0;
    W3Map_Free(&doc), free(data);
    return !ok || !fits || lost;
}
