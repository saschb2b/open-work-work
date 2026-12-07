/*
 * test_editor_hand.c - helpers of the map editor's test hand (test_editor.h) that need none of test_editor.c's
 * stand-ins: test_editor.c is at the file size limit, so a helper of that kind goes here.
 */
#include "test_editor.h"

cstring_t TE_Tagged(cstring_t text, char tag, char *out, size_t size) {
    char *at = out;
    snprintf(out, size, "%s", text);
    while ((at = strchr(at, '#'))) *at = tag;
    return out;
}
