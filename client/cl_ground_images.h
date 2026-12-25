#ifndef cl_ground_images_h
#define cl_ground_images_h

#include "client.h"

/* The pictures the game keeps lying on the ground (client/cl_ground_images.c). */
void CL_ClearGroundImages(void);
bool CL_ParseGroundImage(sizeBuf_t *msg); /* false, with readcount untouched, for one that is not whole */
void CL_AddGroundImages(viewDef_t *view);

#endif
