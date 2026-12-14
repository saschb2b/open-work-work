/*
 * ed_symcentre.h - the Symmetry tool's centre picked on the map with the eyedropper (ed_symcentre.c,
 * docs/editor/symmetry.md): a vertex of war3map.w3e the mirrors' axes and the turns' point go through instead of the
 * map's centre. ed_sym.c reads it for each symmetry, hands it a press while picking and draws the axes; ed_sym.c's
 * menu and init add its rows and Command Palette entries.
 */
#ifndef ed_symcentre_h
#define ed_symcentre_h

#include "ed_local.h"

#define ED_SYM_CENTRE_ROWS 2 // Advanced menu rows: Pick Symmetry Centre, Reset Symmetry Centre

/* The vertex (column, row) nearest world point x, y; false off the map. */
bool Ed_SymSnap(float x, float y, int32_t vert[2]);
/* The centre at the vertex nearest x, y, for the open map's terrain until it is reset, another map is opened or the
 * map is resized; false, and unchanged, off the map. */
bool Ed_SymCentre(float x, float y);
void Ed_SymCentreReset(void);
/* The centre in half vertices from war3map.w3e's first vertex: the picked vertex's, else the middle of the grid (on an
 * even side between two vertices); true when picked. */
bool Ed_SymCentreHalf(int32_t half[2]);

/* The eyedropper: the next press on the map picks the centre, until then, Escape or another tool; the armed mode
 * stays armed for the press after. */
void Ed_SymPickArm(void);
bool Ed_SymPicking(void);
bool Ed_SymCentrePress(SDL_Event const *e);
void Ed_SymCentreCancel(void);

void Ed_SymCentreMenu(void);
void Ed_SymCentreInit(void);

#endif
