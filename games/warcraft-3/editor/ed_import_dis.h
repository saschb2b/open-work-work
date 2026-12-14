/*
 * ed_import_dis.h - a command button icon imported without its disabled look (ed_import_dis.c,
 * docs/editor/disabled-icons.md): the game draws an unavailable button with the art at war3skins.txt's
 * CommandButtonDisabledArtPath plus "DIS" plus the icon's file name, so an imported BTN icon whose DISBTN the map
 * lacks shows bright when it should be dark. A toast offers to make it as retail's DISBTN art is made. ed_import.c
 * hands it each file that joined.
 */
#ifndef ed_import_dis_h
#define ed_import_dis_h

#include "ed_local.h"
#include "games/warcraft-3/common/w3_blp.h"

void Ed_ImportDisLoad(void);
/* A file that joined the map at an archive path: a BTN*.blp whose disabled icon the map lacks is offered. */
void Ed_ImportDisNote(cstring_t name);
/* The disabled icon's archive path for an icon's; false when war3skins.txt gave no CommandButtonDisabledArtPath or
 * it does not fit. */
bool Ed_ImportDisPath(cstring_t icon, char *out, size_t size);
/* Retail's disabled look on an icon, in place: measured on 1.29.2's BTN and DISBTN pairs (ed_import_dis.c). */
void Ed_ImportDisImage(w3Image_t *img);

#endif
