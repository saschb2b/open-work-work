/*
 * maptool_props.inc - maptool -props (included by maptool.c): war3map.w3i's camera bounds and texts against the Map
 * Properties dialog's rules (w3_props.c), and -set and -margins, which change them as the dialog does
 * (docs/editor.md#map-properties).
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
    if (ok && p->margined) memcpy(w3i->margins, p->margins, sizeof(w3i->margins)), W3_CameraBounds(w3i, w3e);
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
