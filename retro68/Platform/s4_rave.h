/* S4 PPC: the device the GfxEngine's hardware landscape (Direct3D 7 in
 * the original, RAVE in the port; docs/plan.md "Renderers") renders on.
 * Everything else, engine choice, draw context, textures and drawing,
 * the GfxEngine does with RAVE calls itself (Landscape.cpp).
 *
 * Mac (rave_mac.c): the main GDevice, when QuickDraw 3D RAVE is installed
 * (weak import: Macs without it run the software renderer). Host
 * (rave_host.c, Platform/rave-host/RAVE.h): a memory device of the given
 * size and one software engine. */
#ifndef S4_RAVE_H
#define S4_RAVE_H

#include <RAVE.h>
#ifdef macintosh
#include <QD3DAcceleration.h>          /* kQAVendor_xxx, kQAEngine_xxx */
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Fills device for a width x height draw context; 0 when there is no
   RAVE. */
int S4RaveDevice(TQADevice *device, int width, int height);

#ifdef __cplusplus
}
#endif

#endif
